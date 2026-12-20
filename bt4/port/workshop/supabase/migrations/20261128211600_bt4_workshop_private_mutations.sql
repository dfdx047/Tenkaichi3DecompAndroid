-- Keep privileged Workshop operations behind invoker RPCs with the same public API.
alter function public.bt4_zw_workshop_publish(text, integer, text, text, text, text, smallint, text, text)
    set schema bt4_zw_workshop_internal;
alter function public.bt4_zw_workshop_remove(text, integer)
    set schema bt4_zw_workshop_internal;

create function public.bt4_zw_workshop_publish(
    p_id text, p_expected_revision integer, p_name text, p_title text, p_bio text,
    p_tags text, p_body_id smallint, p_recipe text, p_cover_hex text default null
) returns integer
language sql security invoker set search_path = ''
as $$
    select bt4_zw_workshop_internal.bt4_zw_workshop_publish(
        p_id, p_expected_revision, p_name, p_title, p_bio, p_tags, p_body_id, p_recipe, p_cover_hex
    );
$$;

create function public.bt4_zw_workshop_remove(p_id text, p_expected_revision integer)
returns boolean
language sql security invoker set search_path = ''
as $$
    select bt4_zw_workshop_internal.bt4_zw_workshop_remove(p_id, p_expected_revision);
$$;

revoke all on function public.bt4_zw_workshop_publish(text, integer, text, text, text, text, smallint, text, text)
    from public, anon, authenticated;
revoke all on function public.bt4_zw_workshop_remove(text, integer) from public, anon, authenticated;
grant execute on function public.bt4_zw_workshop_publish(text, integer, text, text, text, text, smallint, text, text)
    to authenticated;
grant execute on function public.bt4_zw_workshop_remove(text, integer) to authenticated;
