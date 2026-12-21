import {PASSWORD_SCHEMA} from './online_password.mjs';
// Persistent data lives in SQLite, not the JavaScript heap. No fight frames are stored here.
export const ONLINE_SCHEMA = `${PASSWORD_SCHEMA}
CREATE TABLE IF NOT EXISTS online_users(id TEXT PRIMARY KEY, created_at INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS online_costume_grants(
    user_id TEXT NOT NULL REFERENCES online_users(id),
    costume TEXT NOT NULL CHECK (costume IN ('gohan-black-saiyaman','videl-great-saiyawoman')),
    PRIMARY KEY(user_id,costume)
);
CREATE TABLE IF NOT EXISTS online_aliases(source TEXT NOT NULL, subject TEXT NOT NULL, user_id TEXT NOT NULL REFERENCES online_users(id), PRIMARY KEY(source,subject));
CREATE TABLE IF NOT EXISTS online_sessions(hash TEXT PRIMARY KEY, user_id TEXT NOT NULL REFERENCES online_users(id), expires INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS online_sessions_expiry ON online_sessions(expires);
CREATE TABLE IF NOT EXISTS online_names(user_id TEXT PRIMARY KEY REFERENCES online_users(id), name TEXT NOT NULL, normalized TEXT NOT NULL UNIQUE);
CREATE TABLE IF NOT EXISTS online_profile_countries(user_id TEXT PRIMARY KEY REFERENCES online_users(id), country TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS online_profile_cards(user_id TEXT PRIMARY KEY REFERENCES online_users(id),name_color INTEGER NOT NULL DEFAULT 0,background INTEGER NOT NULL DEFAULT 0,decoration INTEGER NOT NULL DEFAULT 0,premium_until INTEGER NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS online_profile_grants(user_id TEXT PRIMARY KEY REFERENCES online_users(id),until_ms INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS online_profile_payments(payment_id TEXT PRIMARY KEY,user_id TEXT NOT NULL REFERENCES online_users(id),paid_at INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS online_profile_payments_user ON online_profile_payments(user_id);
CREATE TABLE IF NOT EXISTS online_profile_refunds(payment_id TEXT PRIMARY KEY);
CREATE TABLE IF NOT EXISTS online_profile_kofi_orders(code TEXT PRIMARY KEY,user_id TEXT NOT NULL REFERENCES online_users(id),made INTEGER NOT NULL,expires INTEGER NOT NULL,payment_id TEXT);
CREATE INDEX IF NOT EXISTS online_profile_kofi_orders_user ON online_profile_kofi_orders(user_id,made);
CREATE INDEX IF NOT EXISTS online_profile_kofi_orders_expiry ON online_profile_kofi_orders(expires);
CREATE TABLE IF NOT EXISTS online_profile_media(user_id TEXT NOT NULL REFERENCES online_users(id),kind TEXT NOT NULL CHECK(kind IN ('avatar','motion','banner')),id TEXT NOT NULL UNIQUE,body TEXT NOT NULL,updated INTEGER NOT NULL,PRIMARY KEY(user_id,kind));
CREATE TABLE IF NOT EXISTS online_profile_banner_motion(user_id TEXT PRIMARY KEY REFERENCES online_users(id),id TEXT NOT NULL UNIQUE,body TEXT NOT NULL,updated INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS online_rooms(id TEXT PRIMARY KEY, code TEXT NOT NULL UNIQUE, generation TEXT NOT NULL UNIQUE, owner TEXT NOT NULL, mode TEXT NOT NULL, wire TEXT NOT NULL, content TEXT NOT NULL, rules TEXT NOT NULL, capacity INTEGER NOT NULL, listed INTEGER NOT NULL, joinable INTEGER NOT NULL, expires INTEGER NOT NULL, next_peer INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS online_rooms_expiry ON online_rooms(expires);
CREATE TABLE IF NOT EXISTS online_members(user_id TEXT PRIMARY KEY, room TEXT NOT NULL REFERENCES online_rooms(id) ON DELETE CASCADE, peer INTEGER NOT NULL, name TEXT NOT NULL, role TEXT NOT NULL, udp TEXT, UNIQUE(room,peer));
CREATE TABLE IF NOT EXISTS online_queue(user_id TEXT PRIMARY KEY, mode TEXT NOT NULL, wire TEXT NOT NULL, content TEXT NOT NULL, rules TEXT NOT NULL, name TEXT NOT NULL, expires INTEGER NOT NULL, made INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS online_queue_matching ON online_queue(mode,wire,content,rules,made);
CREATE TABLE IF NOT EXISTS ranked_queue_preferences(
    user_id TEXT PRIMARY KEY REFERENCES online_queue(user_id) ON DELETE CASCADE,
    points TEXT NOT NULL, region TEXT NOT NULL, region_only INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS ranked_v2_matches(match_id TEXT PRIMARY KEY REFERENCES ranked_matches(id));
CREATE TABLE IF NOT EXISTS ranked_v2_performance(
    match_id TEXT NOT NULL REFERENCES ranked_matches(id), user_id TEXT NOT NULL, observed INTEGER NOT NULL,
    PRIMARY KEY(match_id,user_id)
);
CREATE TABLE IF NOT EXISTS ranked_v2_rematches(
    match_id TEXT PRIMARY KEY REFERENCES ranked_matches(id), prior TEXT UNIQUE NOT NULL REFERENCES ranked_matches(id),
    round INTEGER NOT NULL CHECK(round BETWEEN 2 AND 3)
);
CREATE TABLE IF NOT EXISTS ranked_queue_rematches(
    user_id TEXT PRIMARY KEY REFERENCES online_queue(user_id) ON DELETE CASCADE,
    prior TEXT NOT NULL REFERENCES ranked_matches(id)
);
CREATE TABLE IF NOT EXISTS online_sanctions(
    user_id TEXT PRIMARY KEY REFERENCES online_users(id),
    reason TEXT NOT NULL, expires INTEGER, updated INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS online_signals(id INTEGER PRIMARY KEY AUTOINCREMENT, room TEXT NOT NULL, generation TEXT NOT NULL, recipient TEXT NOT NULL, body TEXT NOT NULL, expires INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS online_signals_recipient ON online_signals(recipient,id);
CREATE TABLE IF NOT EXISTS online_presence(user_id TEXT PRIMARY KEY, expires INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS ranked_players(user_id TEXT NOT NULL, ruleset TEXT NOT NULL, name TEXT NOT NULL, rating INTEGER NOT NULL DEFAULT 1000 CHECK(rating BETWEEN 0 AND 100000), wins INTEGER NOT NULL DEFAULT 0, losses INTEGER NOT NULL DEFAULT 0, PRIMARY KEY(user_id,ruleset));
CREATE TABLE IF NOT EXISTS ranked_matches(id TEXT PRIMARY KEY, season TEXT NOT NULL, a TEXT NOT NULL, b TEXT NOT NULL, admitted INTEGER NOT NULL, started_a INTEGER, started_b INTEGER, seen_a INTEGER NOT NULL, seen_b INTEGER NOT NULL, completed INTEGER, winner TEXT, digest TEXT, void INTEGER NOT NULL DEFAULT 0, chars TEXT);
CREATE TABLE IF NOT EXISTS ranked_skill_reports(match_id TEXT NOT NULL, user_id TEXT NOT NULL, stats TEXT NOT NULL, PRIMARY KEY(match_id,user_id));
CREATE TABLE IF NOT EXISTS ranked_skill(user_id TEXT PRIMARY KEY, samples INTEGER NOT NULL, counter_rate REAL NOT NULL, combo_avg REAL NOT NULL);
CREATE TABLE IF NOT EXISTS ranked_reports(match_id TEXT NOT NULL, user_id TEXT NOT NULL, outcome INTEGER NOT NULL, digest TEXT NOT NULL, PRIMARY KEY(match_id,user_id));
CREATE TABLE IF NOT EXISTS ranked_abandonments(match_id TEXT PRIMARY KEY REFERENCES ranked_matches(id),penalty INTEGER NOT NULL CHECK(penalty=100),quitter TEXT,reason TEXT CHECK(reason IN ('local_quit','liveness_timeout')),confirmed INTEGER,penalty_applied INTEGER,reward_applied INTEGER);
CREATE TABLE IF NOT EXISTS ranked_disconnect_claims(match_id TEXT NOT NULL REFERENCES ranked_matches(id),claimant TEXT NOT NULL,began INTEGER NOT NULL,last_seen INTEGER NOT NULL,PRIMARY KEY(match_id,claimant));
CREATE INDEX IF NOT EXISTS ranked_disconnect_claims_seen ON ranked_disconnect_claims(last_seen);
CREATE TABLE IF NOT EXISTS ranked_history(match_id TEXT NOT NULL, user_id TEXT NOT NULL, before_rating INTEGER NOT NULL, after_rating INTEGER NOT NULL, delta INTEGER NOT NULL, PRIMARY KEY(match_id,user_id));
CREATE TABLE IF NOT EXISTS ranked_streaks(user_id TEXT PRIMARY KEY, wins INTEGER NOT NULL, points INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS ranked_streak_matches(match_id TEXT PRIMARY KEY);
CREATE TABLE IF NOT EXISTS ranked_reviews(match_id TEXT PRIMARY KEY, created INTEGER NOT NULL, reason TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS ranked_resets(id TEXT PRIMARY KEY, applied INTEGER NOT NULL, old_season TEXT, new_season TEXT NOT NULL, reason TEXT NOT NULL, standings TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS ranked_reset_players(reset_id TEXT NOT NULL REFERENCES ranked_resets(id),user_id TEXT NOT NULL,ruleset TEXT NOT NULL,name TEXT NOT NULL,rating INTEGER NOT NULL,wins INTEGER NOT NULL,losses INTEGER NOT NULL,streak_wins INTEGER NOT NULL,streak_points INTEGER NOT NULL,PRIMARY KEY(reset_id,user_id,ruleset));
CREATE TABLE IF NOT EXISTS ranked_rock_rolls(match_id TEXT PRIMARY KEY REFERENCES ranked_matches(id),seed INTEGER NOT NULL CHECK(seed BETWEEN 1 AND 8388608));
CREATE TABLE IF NOT EXISTS ranked_rock_claims(match_id TEXT NOT NULL REFERENCES ranked_rock_rolls(match_id),user_id TEXT NOT NULL,event INTEGER NOT NULL,PRIMARY KEY(match_id,user_id));
CREATE TABLE IF NOT EXISTS ranked_rock_finds(match_id TEXT PRIMARY KEY REFERENCES ranked_rock_rolls(match_id),user_id TEXT NOT NULL,event INTEGER NOT NULL,ball INTEGER NOT NULL CHECK(ball BETWEEN 0 AND 7),found INTEGER NOT NULL);
CREATE UNIQUE INDEX IF NOT EXISTS ranked_rock_collection ON ranked_rock_finds(user_id,ball) WHERE ball>0;
CREATE TABLE IF NOT EXISTS quick_rock_queue(user_id TEXT PRIMARY KEY REFERENCES online_queue(user_id) ON DELETE CASCADE);
CREATE TABLE IF NOT EXISTS quick_rock_matches(match_id TEXT PRIMARY KEY,a TEXT NOT NULL,b TEXT NOT NULL,seed INTEGER NOT NULL,admitted INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS quick_rock_claims(match_id TEXT NOT NULL REFERENCES quick_rock_matches(match_id),user_id TEXT NOT NULL,event INTEGER NOT NULL,PRIMARY KEY(match_id,user_id));
CREATE TABLE IF NOT EXISTS quick_rock_finds(match_id TEXT PRIMARY KEY REFERENCES quick_rock_matches(match_id),user_id TEXT NOT NULL,event INTEGER NOT NULL,ball INTEGER NOT NULL CHECK(ball BETWEEN 0 AND 7),found INTEGER NOT NULL);
CREATE UNIQUE INDEX IF NOT EXISTS quick_rock_collection ON quick_rock_finds(user_id,ball) WHERE ball>0;
CREATE TABLE IF NOT EXISTS ranked_collections(position INTEGER PRIMARY KEY AUTOINCREMENT,user_id TEXT NOT NULL UNIQUE,completed INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS ranked_matches_pair_completed ON ranked_matches(a,b,completed DESC);
CREATE TABLE IF NOT EXISTS ranked_weekly(season TEXT NOT NULL, user_id TEXT NOT NULL, wins INTEGER NOT NULL DEFAULT 0, losses INTEGER NOT NULL DEFAULT 0, PRIMARY KEY(season,user_id));
CREATE TABLE IF NOT EXISTS ranked_top(season TEXT PRIMARY KEY, updated INTEGER NOT NULL, entries TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS online_meta(key TEXT PRIMARY KEY, value TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS online_import_batches(id TEXT PRIMARY KEY, source TEXT NOT NULL, digest TEXT NOT NULL, imported INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS online_legacy(source TEXT NOT NULL, table_name TEXT NOT NULL, row_key TEXT NOT NULL, body TEXT NOT NULL, PRIMARY KEY(source,table_name,row_key));
CREATE INDEX IF NOT EXISTS online_legacy_tablename ON online_legacy(table_name);
CREATE TABLE IF NOT EXISTS online_budgets(subject TEXT NOT NULL, operation TEXT NOT NULL, minute INTEGER NOT NULL, n INTEGER NOT NULL, PRIMARY KEY(subject,operation,minute));
CREATE TABLE IF NOT EXISTS online_turn(user_id TEXT NOT NULL, generation TEXT NOT NULL, body TEXT NOT NULL, expires INTEGER NOT NULL, PRIMARY KEY(user_id,generation));
`;
