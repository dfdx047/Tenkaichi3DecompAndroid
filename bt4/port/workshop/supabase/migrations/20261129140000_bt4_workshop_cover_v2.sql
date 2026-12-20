begin;

alter table public.bt4_zw_workshop_payloads
    drop constraint bt4_zw_workshop_payloads_cover_hex_check,
    add constraint bt4_zw_workshop_payloads_cover_hex_check
    check (cover_hex is null or (
        octet_length(cover_hex) in (32768, 106496) and cover_hex ~ '^[0-9a-f]+$'
    )) not valid;

create or replace function bt4_zw_workshop_internal.read_package_asset(p_id text, p_expected_revision integer, p_kind text)
returns text
language sql stable security definer set search_path = ''
as $$
    select case p_kind
        when 'cover' then left(p.cover_hex, 32768)
        when 'cover_v2' then p.cover_hex
        when 'recipe' then case when p.bundle is null then p.recipe end
        when 'package' then case when p.bundle is null then p.recipe
                            else 'ZWB1:' || replace(encode(p.bundle, 'base64'), E'\n', '') end
    end
    from public.bt4_zw_workshop_entries e
    join public.bt4_zw_workshop_payloads p on p.entry_id = e.id
    where e.id = p_id and e.revision = p_expected_revision
    and (not e.hidden or e.author_id = auth.uid());
$$;

commit;
