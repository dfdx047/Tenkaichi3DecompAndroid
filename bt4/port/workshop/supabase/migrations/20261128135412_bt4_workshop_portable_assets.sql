begin;

alter table public.bt4_zw_workshop_payloads
    add column bundle bytea check (bundle is null or octet_length(bundle) between 12 and 16777216);

-- The RPC is exposed through an invoker wrapper. The writer lives outside the
-- Data API schema and continues using the original author and revision checks.
create schema if not exists bt4_zw_workshop_internal;
revoke all on schema bt4_zw_workshop_internal from public, anon, authenticated;
grant usage on schema bt4_zw_workshop_internal to anon, authenticated;

create function bt4_zw_workshop_internal.publish_package(
    p_id text, p_expected_revision integer, p_name text, p_title text, p_bio text,
    p_tags text, p_body_id smallint, p_recipe text, p_cover_hex text, p_bundle text
) returns integer
language plpgsql security definer set search_path = ''
as $$
declare
    author uuid := auth.uid();
    previous bytea;
    payload bytea;
    stored_recipe text;
    revision_no integer;
begin
    if author is null or (auth.jwt()->'app_metadata'->>'provider') is distinct from 'discord'
        or coalesce((auth.jwt()->>'is_anonymous')::boolean, false) then
        raise insufficient_privilege using message = 'A Discord account is required to publish.';
    end if;
    perform pg_catalog.pg_advisory_xact_lock(pg_catalog.hashtextextended(author::text, 0));

    if p_bundle is not null then
        if p_expected_revision is distinct from 0 or length(p_bundle) not between 16 and 22369624
            or length(p_bundle) % 4 <> 0
            or translate(p_bundle, 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=', '') <> '' then
            raise invalid_parameter_value using message = 'Invalid Workshop package.';
        end if;
        payload := decode(p_bundle, 'base64');
        if octet_length(payload) not between 12 and 16777216
            or substring(payload for 8) <> decode('5a57523201000000', 'hex') then
            raise invalid_parameter_value using message = 'Invalid Workshop package.';
        end if;
        if get_byte(payload, 8) not between 1 and 128 or substring(payload from 10 for 3) <> decode('000000', 'hex') then
            raise invalid_parameter_value using message = 'Invalid Workshop fighter count.';
        end if;
    end if;

    select p.bundle, p.recipe into previous, stored_recipe
    from public.bt4_zw_workshop_payloads p
    join public.bt4_zw_workshop_entries e on e.id = p.entry_id
    where e.id = p_id and e.author_id = author;

    if not found and p_expected_revision > 0 then
        raise serialization_failure using message = 'The publication changed. Refresh the catalogue and try again.';
    end if;
    if found and p_expected_revision = 0 and previous is distinct from payload then
        raise unique_violation using message = 'A different package is already published under this ID.';
    end if;
    if previous is not null and p_recipe is not null and p_recipe is distinct from stored_recipe and p_expected_revision > 0 then
        raise invalid_parameter_value using message = 'A published Workshop package cannot be replaced.';
    end if;
    revision_no := public.bt4_zw_workshop_publish(p_id, p_expected_revision, p_name, p_title, p_bio,
                                              p_tags, p_body_id, coalesce(p_recipe, stored_recipe), p_cover_hex);
    if payload is not null and previous is null then
        perform pg_catalog.pg_advisory_xact_lock(1978955031, 20261128);
        if (select coalesce(sum(octet_length(p.bundle)), 0) from public.bt4_zw_workshop_payloads p
            join public.bt4_zw_workshop_entries e on e.id = p.entry_id where e.author_id = author)
            + octet_length(payload) > 67108864 then
            raise program_limit_exceeded using message = 'Your Workshop packages exceed your storage limit.';
        end if;
        if (select coalesce(sum(octet_length(bundle)), 0) from public.bt4_zw_workshop_payloads)
            + octet_length(payload) > 268435456 then
            raise program_limit_exceeded using message = 'The Workshop package storage limit was reached.';
        end if;
        update public.bt4_zw_workshop_payloads set bundle = payload where entry_id = p_id;
    end if;
    return revision_no;
end;
$$;

create function public.bt4_zw_workshop_publish_package(
    p_id text, p_expected_revision integer, p_name text, p_title text, p_bio text,
    p_tags text, p_body_id smallint, p_recipe text, p_cover_hex text default null, p_bundle text default null
) returns integer
language sql security invoker set search_path = ''
as $$
    select bt4_zw_workshop_internal.publish_package(p_id, p_expected_revision, p_name, p_title, p_bio,
                                                p_tags, p_body_id, p_recipe, p_cover_hex, p_bundle);
$$;

revoke all on function bt4_zw_workshop_internal.publish_package(text, integer, text, text, text, text, smallint, text, text, text)
    from public, anon, authenticated;
revoke all on function public.bt4_zw_workshop_publish_package(text, integer, text, text, text, text, smallint, text, text, text)
    from public, anon, authenticated;
grant execute on function bt4_zw_workshop_internal.publish_package(text, integer, text, text, text, text, smallint, text, text, text)
    to authenticated;
grant execute on function public.bt4_zw_workshop_publish_package(text, integer, text, text, text, text, smallint, text, text, text)
    to authenticated;

create function bt4_zw_workshop_internal.keep_package_recipe()
returns trigger language plpgsql set search_path = ''
as $$
begin
    if old.bundle is not null and new.recipe is distinct from old.recipe then
        raise invalid_parameter_value using message = 'A published Workshop package cannot be replaced.';
    end if;
    return new;
end;
$$;

create trigger bt4_zw_workshop_keep_package_recipe
before update of recipe on public.bt4_zw_workshop_payloads
for each row execute function bt4_zw_workshop_internal.keep_package_recipe();

create function bt4_zw_workshop_internal.read_package_asset(p_id text, p_expected_revision integer, p_kind text)
returns text
language sql stable security definer set search_path = ''
as $$
    select case p_kind
        when 'cover' then p.cover_hex
        when 'recipe' then case when p.bundle is null then p.recipe end
        when 'package' then case when p.bundle is null then p.recipe
                            else 'ZWB1:' || replace(encode(p.bundle, 'base64'), E'\n', '') end
    end
    from public.bt4_zw_workshop_entries e
    join public.bt4_zw_workshop_payloads p on p.entry_id = e.id
    where e.id = p_id and e.revision = p_expected_revision
    and (not e.hidden or e.author_id = auth.uid());
$$;

revoke all on function bt4_zw_workshop_internal.read_package_asset(text, integer, text) from public, anon, authenticated;
grant execute on function bt4_zw_workshop_internal.read_package_asset(text, integer, text) to anon, authenticated;

create or replace function public.bt4_zw_workshop_asset(p_id text, p_expected_revision integer, p_kind text)
returns text
language sql stable security invoker set search_path = ''
as $$
    select bt4_zw_workshop_internal.read_package_asset(p_id, p_expected_revision, p_kind);
$$;

commit;
