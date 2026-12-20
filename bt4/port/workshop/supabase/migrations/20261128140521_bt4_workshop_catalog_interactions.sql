begin;

alter table public.bt4_zw_workshop_entries
    add column like_count integer not null default 0 check (like_count >= 0),
    add column download_count integer not null default 0 check (download_count >= 0);
update public.bt4_zw_workshop_entries e set like_count = x.likes
from (select entry_id, count(*)::integer as likes from public.bt4_zw_workshop_favorites group by entry_id) x
where x.entry_id = e.id;

create index bt4_zw_workshop_entries_public_likes
    on public.bt4_zw_workshop_entries (like_count desc, created_at desc, id desc) where not hidden;
create index bt4_zw_workshop_entries_public_downloads
    on public.bt4_zw_workshop_entries (download_count desc, created_at desc, id desc) where not hidden;

-- The relationship is visible in the catalogue query. RLS exposes only the
-- signed-in player's own row, and no rows when a player browses anonymously.
grant select on public.bt4_zw_workshop_favorites to anon;

create table public.bt4_zw_workshop_installs (
    entry_id text not null references public.bt4_zw_workshop_entries(id) on delete cascade,
    user_id uuid not null references auth.users(id) on delete cascade,
    primary key (entry_id, user_id)
);
alter table public.bt4_zw_workshop_installs enable row level security;
revoke all on public.bt4_zw_workshop_installs from public, anon, authenticated;

create function bt4_zw_workshop_internal.count_favorite()
returns trigger language plpgsql security definer set search_path = ''
as $$
begin
    if tg_op = 'INSERT' then
        update public.bt4_zw_workshop_entries set like_count = like_count + 1 where id = new.entry_id;
    else
        update public.bt4_zw_workshop_entries set like_count = like_count - 1 where id = old.entry_id;
    end if;
    return null;
end;
$$;
revoke all on function bt4_zw_workshop_internal.count_favorite() from public, anon, authenticated;
create trigger bt4_zw_workshop_favorite_count after insert or delete on public.bt4_zw_workshop_favorites
for each row execute function bt4_zw_workshop_internal.count_favorite();

create function public.bt4_zw_workshop_set_favorite(p_id text, p_liked boolean)
returns boolean language plpgsql security invoker set search_path = ''
as $$
begin
    if auth.uid() is null or p_liked is null
        or (auth.jwt()->'app_metadata'->>'provider') is distinct from 'discord' then
        raise insufficient_privilege using message = 'A Discord account is required.';
    end if;
    if p_liked then
        insert into public.bt4_zw_workshop_favorites(entry_id) values (p_id) on conflict do nothing;
    else
        delete from public.bt4_zw_workshop_favorites where entry_id = p_id;
    end if;
    return p_liked;
end;
$$;

create function bt4_zw_workshop_internal.record_install(p_id text, p_revision integer)
returns boolean language plpgsql security definer set search_path = ''
as $$
declare
    player uuid := auth.uid();
begin
    if player is null or (auth.jwt()->'app_metadata'->>'provider') is distinct from 'discord' then
        raise insufficient_privilege using message = 'A Discord account is required.';
    end if;
    perform 1 from public.bt4_zw_workshop_entries where id = p_id and revision = p_revision and not hidden for no key update;
    if not found then
        return false;
    end if;
    insert into public.bt4_zw_workshop_installs(entry_id, user_id) values (p_id, player) on conflict do nothing;
    if found then
        update public.bt4_zw_workshop_entries set download_count = download_count + 1 where id = p_id;
    end if;
    return true;
end;
$$;

create function public.bt4_zw_workshop_record_install(p_id text, p_revision integer)
returns boolean language sql security invoker set search_path = ''
as $$
    select bt4_zw_workshop_internal.record_install(p_id, p_revision);
$$;

revoke all on function public.bt4_zw_workshop_set_favorite(text, boolean) from public, anon, authenticated;
revoke all on function public.bt4_zw_workshop_record_install(text, integer) from public, anon, authenticated;
revoke all on function bt4_zw_workshop_internal.record_install(text, integer) from public, anon, authenticated;
grant execute on function public.bt4_zw_workshop_set_favorite(text, boolean) to authenticated;
grant execute on function public.bt4_zw_workshop_record_install(text, integer) to authenticated;
grant execute on function bt4_zw_workshop_internal.record_install(text, integer) to authenticated;

commit;
