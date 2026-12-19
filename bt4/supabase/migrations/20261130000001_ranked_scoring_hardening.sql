-- Ranked scoring, fairness, and concurrency hardening:
--  1. Enables the daily 4-match pair cap (ranked_config.pair_day_cap = 4) against win-trading.
--  2. Tracks draws explicitly in ranked_players and ranked_profiles.
--  3. Replaces flat +/-16 forfeit payouts with fair Elo (winner gets normal Elo; quitter loses at least 16,
--     preventing low-Elo burner alts from farming +16 per forfeit).
--  4. Replaces the global advisory lock (5454, 4001) with per-match advisory locks
--     pg_advisory_xact_lock(5454, hashtext(match_id::text)) so concurrent matches/heartbeats do not serialize.
--  5. Fixes status without explicit ruleset (defaults to 'solo') and returns current rating + delta:0 on capped matches.
begin;
set local lock_timeout = '2s';
set local statement_timeout = '15s';

alter table bt4_private.ranked_config alter column pair_day_cap set default 4;
update bt4_private.ranked_config set pair_day_cap = 4 where singleton and pair_day_cap = 0;

alter table bt4_private.ranked_players add column if not exists draws integer not null default 0 check(draws >= 0);
alter table bt4_private.ranked_profiles add column if not exists draws integer not null default 0 check(draws >= 0);

create or replace function bt4_private.ranked_record_result(p_match uuid, p_winner uuid, p_digest text) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 m bt4_private.ranked_matches%rowtype;
 a integer; b integer; norm_gain integer; delta_a integer; delta_b integer; outcome numeric;
 pair_day date; pair_rated integer; is_rated boolean; took_ms integer; cap smallint;
begin
 if p_digest is null or p_digest !~ '^[a-f0-9]{64}$' then raise exception 'BAD_DIGEST'; end if;
 if not exists(select 1 from bt4_private.ranked_config where singleton and enabled) then raise exception 'RANKED_NOT_ENABLED'; end if;
 perform pg_advisory_xact_lock(5454, hashtext(p_match::text));
 select * into m from bt4_private.ranked_matches where id = p_match for update;
 if not found then raise exception 'MATCH_NOT_ADMITTED'; end if;
 if m.completed_at is not null then
  if m.winner is not distinct from p_winner and m.result_digest = p_digest then
   return jsonb_build_object('state', 'already_applied');
  end if;
  raise exception 'CONFLICTING_RESULT';
 end if;
 if p_winner is not null and p_winner not in (m.player_a, m.player_b) then raise exception 'BAD_WINNER'; end if;
 if not exists(select 1 from bt4_private.ranked_seasons s where s.id = m.season
  and m.admitted_at >= s.starts_at and m.admitted_at < s.ends_at) then raise exception 'BAD_SEASON'; end if;
 if (select count(*) from bt4_private.ranked_profiles where season = m.season and ruleset = m.ruleset
  and user_id in (m.player_a, m.player_b)) <> 2 then raise exception 'MATCH_NOT_ADMITTED'; end if;

 took_ms := case when m.started_a is not null and m.started_b is not null
  then least(2147483647, greatest(0, (extract(epoch from clock_timestamp() - greatest(m.started_a, m.started_b)) * 1000)::bigint))::integer end;

 select pair_day_cap into cap from bt4_private.ranked_config where singleton;
 is_rated := true;
 if coalesce(cap, 0) > 0 then
  pair_day := (clock_timestamp() at time zone 'America/Sao_Paulo')::date;
  insert into bt4_private.ranked_pair_day(day, ruleset, pa, pb, battles, rated)
   values(pair_day, m.ruleset, least(m.player_a, m.player_b), greatest(m.player_a, m.player_b), 1, 1)
   on conflict(day, ruleset, pa, pb) do update set battles = bt4_private.ranked_pair_day.battles + 1, rated = bt4_private.ranked_pair_day.rated + 1
    where bt4_private.ranked_pair_day.rated < cap
   returning rated into pair_rated;
  is_rated := pair_rated is not null;
 end if;
 if not is_rated then
  update bt4_private.ranked_pair_day set battles = battles + 1
   where day = pair_day and ruleset = m.ruleset and pa = least(m.player_a, m.player_b) and pb = greatest(m.player_a, m.player_b);
  update bt4_private.ranked_matches set winner = p_winner, result_digest = p_digest, completed_at = now(), rated = false, capped = true, duration_ms = took_ms where id = p_match;
  return jsonb_build_object('state', 'applied', 'capped', true, 'delta', 0);
 end if;

 -- Lock both player rows in deterministic UUID order to prevent deadlocks under per-match advisory locks.
 if m.player_a < m.player_b then
  select rating into strict a from bt4_private.ranked_players where ruleset = m.ruleset and user_id = m.player_a for update;
  select rating into strict b from bt4_private.ranked_players where ruleset = m.ruleset and user_id = m.player_b for update;
 else
  select rating into strict b from bt4_private.ranked_players where ruleset = m.ruleset and user_id = m.player_b for update;
  select rating into strict a from bt4_private.ranked_players where ruleset = m.ruleset and user_id = m.player_a for update;
 end if;

 outcome := case when p_winner = m.player_a then 1 when p_winner = m.player_b then 0 else 0.5 end;
 norm_gain := round(32 * (outcome - 1 / (1 + power(10::numeric, (b - a)::numeric / 400))))::integer;
 if m.forfeit_by is not null and p_winner is not null then
  -- Winner receives normal Elo (clamped to [0, 100000] and zero-sum capped by opponent's rating above 100);
  -- quitter loses at least 16 points so abandoning is never cheaper than playing out a loss.
  if p_winner = m.player_a then
   delta_a := greatest(0, least(100000 - a, greatest(0, b - 100), norm_gain));
   delta_b := -least(a + b, greatest(0, b - 100), greatest(16, abs(norm_gain)));
  else
   delta_b := greatest(0, least(100000 - b, greatest(0, a - 100), -norm_gain));
   delta_a := -least(a + b, greatest(0, a - 100), greatest(16, abs(norm_gain)));
  end if;
 else
  norm_gain := greatest(-greatest(0, a - 100), b - 100000, least(greatest(0, b - 100), 100000 - a, norm_gain));
  delta_a := norm_gain;
  delta_b := -norm_gain;
 end if;

 update bt4_private.ranked_players set rating = greatest(0, least(100000, rating + delta_a)), updated_at = now(),
  wins = wins + case when p_winner = m.player_a then 1 else 0 end,
  losses = losses + case when p_winner = m.player_b then 1 else 0 end,
  draws = draws + case when p_winner is null then 1 else 0 end
  where ruleset = m.ruleset and user_id = m.player_a;
 update bt4_private.ranked_players set rating = greatest(0, least(100000, rating + delta_b)), updated_at = now(),
  wins = wins + case when p_winner = m.player_b then 1 else 0 end,
  losses = losses + case when p_winner = m.player_a then 1 else 0 end,
  draws = draws + case when p_winner is null then 1 else 0 end
  where ruleset = m.ruleset and user_id = m.player_b;

 update bt4_private.ranked_profiles set rating = greatest(0, least(100000, a + delta_a)),
  wins = wins + case when p_winner = m.player_a then 1 else 0 end,
  losses = losses + case when p_winner = m.player_b then 1 else 0 end,
  draws = draws + case when p_winner is null then 1 else 0 end
  where season = m.season and ruleset = m.ruleset and user_id = m.player_a;
 update bt4_private.ranked_profiles set rating = greatest(0, least(100000, b + delta_b)),
  wins = wins + case when p_winner = m.player_b then 1 else 0 end,
  losses = losses + case when p_winner = m.player_a then 1 else 0 end,
  draws = draws + case when p_winner is null then 1 else 0 end
  where season = m.season and ruleset = m.ruleset and user_id = m.player_b;

 insert into bt4_private.ranked_rating_history
  values(p_match, m.player_a, a, delta_a, greatest(0, least(100000, a + delta_a))),
        (p_match, m.player_b, b, delta_b, greatest(0, least(100000, b + delta_b)));
 update bt4_private.ranked_matches set winner = p_winner, result_digest = p_digest, completed_at = now(), duration_ms = took_ms where id = p_match;
 return jsonb_build_object('state', 'applied');
end $$;
revoke all on function bt4_private.ranked_record_result(uuid, uuid, text) from public, anon, authenticated;
grant execute on function bt4_private.ranked_record_result(uuid, uuid, text) to service_role;

create or replace function public.bt4_ranked_gameplay_before_solo(p_op text, p_args jsonb default '{}'::jsonb) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 who uuid := auth.uid(); cfg bt4_private.ranked_config%rowtype; route bt4_private.route_config%rowtype;
 format text; sid date; reply jsonb; args jsonb; rid uuid; generation_id uuid; first_player uuid; second_player uuid;
 m bt4_private.ranked_matches%rowtype; mine bt4_private.ranked_reports%rowtype; theirs bt4_private.ranked_reports%rowtype;
 selected_outcome integer; result_hash text; chosen uuid; profile record; match_wire text; initial_rating integer;
 hist_json jsonb;
begin
 if who is null then return jsonb_build_object('error', 'AUTH_REQUIRED'); end if;
 if p_args is null or jsonb_typeof(p_args) <> 'object' or octet_length(p_args::text) > 2048 then
  return jsonb_build_object('error', 'BAD_REQUEST'); end if;
 select * into cfg from bt4_private.ranked_config where singleton;
 if not found then return jsonb_build_object('error', 'RANKED_UNAVAILABLE'); end if;
 select * into route from bt4_private.route_config where singleton;
 if not found then return jsonb_build_object('error', 'SIGNALING_UNAVAILABLE'); end if;
 if cfg.authority_backend <> route.backend_id then return jsonb_build_object('error', 'RANKED_UNAVAILABLE'); end if;
 if p_op in ('status', 'top') then
  reply := public.bt4_ranked_reads(p_op, p_args);
  if p_op = 'status' and not (reply ? 'error') then
   select rating into initial_rating from bt4_private.ranked_players
    where ruleset = coalesce(nullif(p_args->>'ruleset', ''), 'solo') and user_id = who;
   reply := reply || jsonb_build_object('enabled', cfg.enabled and route.admission_open
    and (route.admission_until is null or route.admission_until > clock_timestamp()),
    'rating', coalesce(initial_rating, 1000));
  end if;
  return reply;
 end if;
 if not cfg.enabled then return jsonb_build_object('error', 'RANKED_NOT_ENABLED'); end if;
 if p_op = 'queue' then
  perform bt4_private.budget('ranked_queue', 20);
  format := p_args->>'ruleset';
  if format is null or format not in ('solo', 'teams') then return jsonb_build_object('error', 'BAD_RULESET'); end if;
  if p_args->>'mode' is distinct from 'duel' or p_args->>'rules' is distinct from (case when format = 'solo' then 'S' else 'T' end)
   or length(coalesce(p_args->>'wire', '')) not between 1 and 40 then return jsonb_build_object('error', 'BAD_REQUEST'); end if;
  match_wire := 'ranked-v1:' || (p_args->>'wire');
  args := (p_args - 'ruleset') || jsonb_build_object('wire', match_wire, 'capacity', 2);
  reply := public.bt4_api('queue', args);
  if reply ? 'error' or reply->>'state' = 'waiting' then return reply; end if;
  rid := (reply->>'room')::uuid; generation_id := (reply->>'generation')::uuid;
  if not exists(select 1 from bt4_private.rooms r where r.id = rid and r.generation = generation_id
   and r.mode = 'duel' and r.wire = match_wire and r.rules_key = p_args->>'rules' and r.content = p_args->>'content') then
   return jsonb_build_object('error', 'ALREADY_IN_ROOM'); end if;
  select user_id into first_player from bt4_private.members where room_id = rid and peer = 1;
  select user_id into second_player from bt4_private.members where room_id = rid and peer = 2;
  if first_player is null or second_player is null or first_player = second_player then raise exception 'BAD_MATCH'; end if;
  perform bt4_private.ranked_rollover();
  sid := (bt4_private.ranked_season_at(now()) at time zone 'America/Argentina/Buenos_Aires')::date;
  for profile in select user_id, name from bt4_private.members where room_id = rid and user_id in (first_player, second_player) loop
   insert into bt4_private.ranked_players(ruleset, user_id, name) values(format, profile.user_id, profile.name)
    on conflict(ruleset, user_id) do update set name = excluded.name;
   insert into bt4_private.ranked_profiles(season, ruleset, user_id, name, rating)
    select sid, format, a.user_id, a.name, a.rating from bt4_private.ranked_players a where a.ruleset = format and a.user_id = profile.user_id
    on conflict(season, ruleset, user_id) do update set name = excluded.name;
  end loop;
  insert into bt4_private.ranked_matches(id, season, ruleset, player_a, player_b)
   values(generation_id, sid, format, first_player, second_player) on conflict(id) do nothing;
  return reply || jsonb_build_object('ranked', true, 'ruleset', format);
 elsif p_op = 'report' then
  perform bt4_private.budget('ranked_report', 30);
  generation_id := (p_args->>'match')::uuid;
  if coalesce(p_args->>'outcome', '') !~ '^[012]$' then return jsonb_build_object('error', 'BAD_RESULT'); end if;
  selected_outcome := (p_args->>'outcome')::integer; result_hash := p_args->>'digest';
  if result_hash is null or result_hash !~ '^[a-f0-9]{64}$' then return jsonb_build_object('error', 'BAD_DIGEST'); end if;
  perform pg_advisory_xact_lock(5454, hashtext(generation_id::text));
  select * into m from bt4_private.ranked_matches where id = generation_id for update;
  if not found or who not in (m.player_a, m.player_b) then return jsonb_build_object('error', 'NOT_A_PARTICIPANT'); end if;
  if m.completed_at is null and m.admitted_at < now() - interval '90 minutes' then return jsonb_build_object('error', 'MATCH_EXPIRED'); end if;
  select * into mine from bt4_private.ranked_reports where match_id = m.id and user_id = who;
  if found and (mine.outcome <> selected_outcome or mine.digest <> result_hash) then return jsonb_build_object('error', 'RESULT_CONFLICT'); end if;
  insert into bt4_private.ranked_reports(match_id, user_id, outcome, digest)
   values(m.id, who, selected_outcome, result_hash) on conflict do nothing;
  select * into theirs from bt4_private.ranked_reports where match_id = m.id and user_id <> who;
  if not found then return jsonb_build_object('state', 'waiting'); end if;
  if theirs.outcome <> selected_outcome or theirs.digest <> result_hash then
   update bt4_private.ranked_matches set disputed = true where id = m.id;
   return jsonb_build_object('state', 'disputed');
  end if;
  chosen := case selected_outcome when 0 then m.player_a when 1 then m.player_b else null end;
  reply := bt4_private.ranked_record_result(m.id, chosen, result_hash);
  select jsonb_build_object('rating', h.after, 'delta', h.delta) into hist_json
   from bt4_private.ranked_rating_history h where h.match_id = m.id and h.user_id = who;
  if hist_json is null then
   select jsonb_build_object('rating', p.rating, 'delta', 0) into hist_json
    from bt4_private.ranked_players p where p.ruleset = m.ruleset and p.user_id = who;
  end if;
  return reply || coalesce(hist_json, '{}'::jsonb);
 end if;
 return jsonb_build_object('error', 'BAD_REQUEST');
exception when invalid_text_representation or numeric_value_out_of_range then
 return jsonb_build_object('error', 'BAD_REQUEST');
end $$;
revoke all on function public.bt4_ranked_gameplay_before_solo(text, jsonb) from public, anon, authenticated;

create or replace function public.bt4_ranked_api(p_op text, p_args jsonb default '{}'::jsonb) returns jsonb
language plpgsql security definer set search_path='' as $$
declare
 who uuid := auth.uid(); m bt4_private.ranked_matches%rowtype; match_id uuid;
 stamp timestamptz := clock_timestamp(); reply jsonb; result_hash text;
 quitter uuid; winner uuid; other_seen timestamptz; explicit_quit boolean;
 hist_json jsonb;
begin
 if who is null then return jsonb_build_object('error', 'AUTH_REQUIRED'); end if;
 if p_args is null or jsonb_typeof(p_args) <> 'object' or octet_length(p_args::text) > 2048 or p_op is null then
  return jsonb_build_object('error', 'BAD_REQUEST');
 end if;
 if p_op not in ('heartbeat', 'forfeit') then return public.bt4_ranked_gameplay(p_op, p_args); end if;
 if not exists(select 1 from bt4_private.ranked_config c join bt4_private.route_config r on r.singleton
  where c.singleton and c.enabled and c.authority_backend = r.backend_id) then
  return jsonb_build_object('error', 'RANKED_UNAVAILABLE');
 end if;
 perform bt4_private.budget('ranked_liveness', 40);
 match_id := (p_args->>'match')::uuid;
 perform pg_advisory_xact_lock(5454, hashtext(match_id::text));
 select * into m from bt4_private.ranked_matches where id = match_id for update;
 if not found or who not in (m.player_a, m.player_b) then return jsonb_build_object('error', 'NOT_A_PARTICIPANT'); end if;
 if m.completed_at is not null then
  select jsonb_build_object('rating', h.after, 'delta', h.delta) into hist_json
   from bt4_private.ranked_rating_history h where h.match_id = m.id and h.user_id = who;
  if hist_json is null then
   select jsonb_build_object('rating', p.rating, 'delta', 0) into hist_json
    from bt4_private.ranked_players p where p.ruleset = m.ruleset and p.user_id = who;
  end if;
  return jsonb_build_object('state', 'already_applied') || coalesce(hist_json, '{}'::jsonb);
 end if;
 if m.abandonment_void or m.admitted_at < stamp - interval '90 minutes' then return jsonb_build_object('state', 'expired'); end if;

 explicit_quit := p_op = 'forfeit' and coalesce(p_args->>'reason', '') = 'local_quit';
 if p_op = 'forfeit' and not explicit_quit then
  update bt4_private.ranked_matches set
   quit_a = case when who = player_a then coalesce(quit_a, stamp) else quit_a end,
   quit_b = case when who = player_b then coalesce(quit_b, stamp) else quit_b end
   where id = m.id returning * into m;
  if m.quit_a is not null and m.quit_b is not null then
   update bt4_private.ranked_matches set abandonment_void = true where id = m.id;
   return jsonb_build_object('state', 'expired');
  end if;
  return jsonb_build_object('state', 'waiting');
 end if;

 if not explicit_quit and m.seen_a < stamp - interval '45 seconds' and m.seen_b < stamp - interval '45 seconds' then
  update bt4_private.ranked_matches set abandonment_void = true where id = m.id;
  return jsonb_build_object('state', 'expired');
 end if;
 if p_op = 'heartbeat' then
  update bt4_private.ranked_matches set
   started_a = case when who = player_a then coalesce(started_a, stamp) else started_a end,
   started_b = case when who = player_b then coalesce(started_b, stamp) else started_b end,
   seen_a = case when who = player_a then stamp else seen_a end,
   seen_b = case when who = player_b then stamp else seen_b end
   where id = m.id returning * into m;
 end if;
 if m.started_a is null or m.started_b is null then return jsonb_build_object('state', 'waiting'); end if;

 if explicit_quit then
  quitter := who;
 elsif who = m.player_a and m.quit_b < stamp - interval '15 seconds' and m.quit_a is null then
  quitter := m.player_b;
 elsif who = m.player_b and m.quit_a < stamp - interval '15 seconds' and m.quit_b is null then
  quitter := m.player_a;
 elsif m.quit_a is null and m.quit_b is null then
  other_seen := case when who = m.player_a then m.seen_b else m.seen_a end;
  if other_seen < stamp - interval '45 seconds' and (p_args->'peer_gone' = 'true'::jsonb or
   (not (p_args ? 'peer_gone') and not exists(
    select 1 from bt4_private.rooms r join bt4_private.members rm on rm.room_id = r.id
    where r.generation = m.id and rm.user_id = who))) then
   quitter := case when who = m.player_a then m.player_b else m.player_a end;
  end if;
 end if;
 if quitter is null then return jsonb_build_object('state', 'waiting'); end if;
 if not explicit_quit and exists(select 1 from bt4_private.ranked_reports where match_id = m.id and
  outcome <> case when quitter = m.player_a then 1 else 0 end) then
  return jsonb_build_object('state', 'waiting');
 end if;
 winner := case when quitter = m.player_a then m.player_b else m.player_a end;
 update bt4_private.ranked_matches set forfeit_by = quitter where id = m.id;
 result_hash := md5(m.id::text || quitter::text) || md5('forfeit-v1:' || m.id::text);
 reply := bt4_private.ranked_record_result(m.id, winner, result_hash);
 select jsonb_build_object('rating', h.after, 'delta', h.delta) into hist_json
  from bt4_private.ranked_rating_history h where h.match_id = m.id and h.user_id = who;
 if hist_json is null then
  select jsonb_build_object('rating', p.rating, 'delta', 0) into hist_json
   from bt4_private.ranked_players p where p.ruleset = m.ruleset and p.user_id = who;
 end if;
 return reply || coalesce(hist_json, '{}'::jsonb);
exception when invalid_text_representation or numeric_value_out_of_range then
 return jsonb_build_object('error', 'BAD_REQUEST');
end $$;
revoke all on function public.bt4_ranked_api(text, jsonb) from public, anon;
grant execute on function public.bt4_ranked_api(text, jsonb) to authenticated;

notify pgrst, 'reload schema';
commit;
