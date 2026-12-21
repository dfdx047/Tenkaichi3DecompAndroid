begin;

create table public.bt4_zw_workshop_entries (
    id text primary key check (id ~ '^w[0-9a-f]{14}$'),
    author_id uuid not null default auth.uid() references auth.users(id) on delete cascade,
    creator text not null,
    name text not null check (char_length(btrim(name)) between 1 and 39 and name !~ '[[:cntrl:]]'),
    title text not null default '' check (char_length(title) <= 39 and title !~ '[[:cntrl:]]'),
    bio text not null default '' check (char_length(bio) <= 159 and bio !~ '[[:cntrl:]]'),
    tags text not null default '' check (char_length(tags) <= 63 and tags !~ '[[:cntrl:]]'),
    body_id smallint not null check (body_id between 0 and 511),
    revision integer not null default 1,
    created_at timestamptz not null default now(),
    updated_at timestamptz not null default now(),
    hidden boolean not null default false,
    cover_available boolean not null,
    format_version smallint not null default 1 check (format_version = 1)
);

create table public.bt4_zw_workshop_payloads (
    entry_id text primary key references public.bt4_zw_workshop_entries(id) on delete cascade,
    recipe text not null check (octet_length(recipe) between 1 and 32768),
    cover_hex text check (cover_hex is null or
        (octet_length(cover_hex) = 32768 and cover_hex ~ '^[0-9a-f]+$'))
);

create table public.bt4_zw_workshop_favorites (
    entry_id text not null references public.bt4_zw_workshop_entries(id) on delete cascade,
    user_id uuid not null default auth.uid() references auth.users(id) on delete cascade,
    primary key (entry_id, user_id)
);

create table public.bt4_zw_workshop_reports (
    entry_id text not null references public.bt4_zw_workshop_entries(id) on delete cascade,
    reporter_id uuid not null default auth.uid() references auth.users(id) on delete cascade,
    reason text not null check (char_length(btrim(reason)) between 1 and 280),
    created_at timestamptz not null default now(),
    primary key (entry_id, reporter_id)
);

create index bt4_zw_workshop_entries_public_recent
    on public.bt4_zw_workshop_entries (created_at desc, id desc) where not hidden;
create index bt4_zw_workshop_entries_author_recent
    on public.bt4_zw_workshop_entries (author_id, created_at desc);
create index bt4_zw_workshop_favorites_by_user on public.bt4_zw_workshop_favorites (user_id, entry_id);

alter table public.bt4_zw_workshop_entries enable row level security;
alter table public.bt4_zw_workshop_payloads enable row level security;
alter table public.bt4_zw_workshop_favorites enable row level security;
alter table public.bt4_zw_workshop_reports enable row level security;

revoke all on public.bt4_zw_workshop_entries, public.bt4_zw_workshop_payloads,
    public.bt4_zw_workshop_favorites, public.bt4_zw_workshop_reports from public, anon, authenticated;

grant select on public.bt4_zw_workshop_entries to anon, authenticated;
grant select, delete on public.bt4_zw_workshop_favorites to authenticated;
grant insert (entry_id) on public.bt4_zw_workshop_favorites to authenticated;
grant insert (entry_id, reason) on public.bt4_zw_workshop_reports to authenticated;

create policy bt4_zw_workshop_visible on public.bt4_zw_workshop_entries for select
    to anon, authenticated using (not hidden or author_id = (select auth.uid()));
create policy bt4_zw_workshop_visible_payloads on public.bt4_zw_workshop_payloads for select
    to anon, authenticated using (exists (
        select 1 from public.bt4_zw_workshop_entries e where e.id = entry_id
    ));
create policy bt4_zw_workshop_own_favorites on public.bt4_zw_workshop_favorites for select
    to authenticated using (user_id = (select auth.uid()));
create policy bt4_zw_workshop_add_favorite on public.bt4_zw_workshop_favorites for insert
    to authenticated with check (user_id = (select auth.uid()) and exists (
        select 1 from public.bt4_zw_workshop_entries e where e.id = entry_id and not e.hidden
    ));
create policy bt4_zw_workshop_remove_favorite on public.bt4_zw_workshop_favorites for delete
    to authenticated using (user_id = (select auth.uid()));
create policy bt4_zw_workshop_file_report on public.bt4_zw_workshop_reports for insert
    to authenticated with check (reporter_id = (select auth.uid()) and exists (
        select 1 from public.bt4_zw_workshop_entries e where e.id = entry_id and not e.hidden
        and e.author_id <> (select auth.uid())
    ));

-- Both parts of a publication commit together. The caller cannot choose its
-- author, change its moderation status, or overwrite a newer revision.
create function public.bt4_zw_workshop_publish(
    p_id text, p_expected_revision integer, p_name text, p_title text, p_bio text,
    p_tags text, p_body_id smallint, p_recipe text, p_cover_hex text default null
) returns integer
language plpgsql security definer set search_path = ''
as $$
declare
    author uuid := auth.uid();
    claims jsonb := auth.jwt();
    creator_name text;
    current_revision integer;
begin
    if author is null or claims->'app_metadata'->>'provider' is distinct from 'discord'
        or coalesce((claims->>'is_anonymous')::boolean, false) then
        raise insufficient_privilege using message = 'A Discord account is required to publish.';
    end if;
    if p_id is null or p_id !~ '^w[0-9a-f]{14}$' or p_expected_revision is null
        or p_expected_revision < 0 or p_recipe is null or octet_length(p_recipe) > 32768
        or p_recipe !~ '(?m)^body=' or p_recipe !~ '(?m)^moves='
        or p_recipe ~* '(?m)^(?!name=|title=)[^\r\n]*mod/' then
        raise invalid_parameter_value using message = 'This recipe must use fighters included in BT3.';
    end if;

    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended(author::text, 0));
    if p_expected_revision = 0 then
        select e.revision into current_revision
            from public.bt4_zw_workshop_entries e
            join public.bt4_zw_workshop_payloads p on p.entry_id = e.id
            where e.id = p_id and e.author_id = author and not e.hidden
            and e.name = p_name and e.title = p_title and e.bio = p_bio and e.tags = p_tags
            and e.body_id = p_body_id and p.recipe = p_recipe
            and p.cover_hex is not distinct from p_cover_hex;
        if found then
            return current_revision;
        end if;
        if (select count(*) from public.bt4_zw_workshop_entries where author_id = author) >= 100 then
            raise program_limit_exceeded using message = 'Your Workshop library has reached its limit.';
        end if;
        creator_name := left(regexp_replace(coalesce(nullif(claims->'user_metadata'->>'preferred_username', ''),
            'Creator'), '[[:cntrl:]]', '', 'g'), 31);
        insert into public.bt4_zw_workshop_entries
            (id, author_id, creator, name, title, bio, tags, body_id, cover_available)
        values (p_id, author, creator_name, p_name, p_title, p_bio, p_tags, p_body_id, p_cover_hex is not null)
        returning revision into current_revision;
        insert into public.bt4_zw_workshop_payloads (entry_id, recipe, cover_hex)
            values (p_id, p_recipe, p_cover_hex);
    else
        update public.bt4_zw_workshop_entries
            set name = p_name, title = p_title, bio = p_bio, tags = p_tags, body_id = p_body_id,
                cover_available = p_cover_hex is not null, revision = revision + 1, updated_at = now()
            where id = p_id and author_id = author and revision = p_expected_revision and not hidden
            returning revision into current_revision;
        if not found then
            raise serialization_failure using message = 'The publication changed. Refresh the catalogue and try again.';
        end if;
        update public.bt4_zw_workshop_payloads
            set recipe = p_recipe, cover_hex = p_cover_hex where entry_id = p_id;
    end if;
    return current_revision;
end;
$$;

create function public.bt4_zw_workshop_remove(p_id text, p_expected_revision integer)
returns boolean
language sql security definer set search_path = ''
as $$
    with removed as (
        delete from public.bt4_zw_workshop_entries
        where id = p_id and author_id = auth.uid() and revision = p_expected_revision
        returning id
    )
    select exists (select 1 from removed);
$$;

create function public.bt4_zw_workshop_asset(
    p_id text, p_expected_revision integer, p_kind text
) returns text
language sql stable security definer set search_path = ''
as $$
    select case p_kind when 'recipe' then p.recipe when 'cover' then p.cover_hex end
    from public.bt4_zw_workshop_entries e
    join public.bt4_zw_workshop_payloads p on p.entry_id = e.id
    where e.id = p_id and e.revision = p_expected_revision
    and (not e.hidden or e.author_id = auth.uid());
$$;

revoke all on function public.bt4_zw_workshop_publish(text, integer, text, text, text, text, smallint, text, text)
    from public, anon, authenticated;
revoke all on function public.bt4_zw_workshop_remove(text, integer) from public, anon, authenticated;
revoke all on function public.bt4_zw_workshop_asset(text, integer, text) from public, anon, authenticated;
grant execute on function public.bt4_zw_workshop_publish(text, integer, text, text, text, text, smallint, text, text)
    to authenticated;
grant execute on function public.bt4_zw_workshop_remove(text, integer) to authenticated;
grant execute on function public.bt4_zw_workshop_asset(text, integer, text) to anon, authenticated;

commit;
