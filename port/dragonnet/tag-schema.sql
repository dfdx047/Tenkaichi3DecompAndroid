-- TAG TEAM rooms (tag.js, /v1/tag): new tables only. Run ONCE in the D1 console of an existing Dragon Net database (or with
-- the other schemas for a new one); nothing else in the database changes. Without them /v1/tag answers 503 and every
-- other request is answered as before.
CREATE TABLE IF NOT EXISTS tag_rooms (id TEXT PRIMARY KEY, generation TEXT NOT NULL, code TEXT NOT NULL UNIQUE, owner TEXT NOT NULL,
 version INTEGER NOT NULL, wire TEXT NOT NULL, content TEXT NOT NULL, rules TEXT NOT NULL, capacity INTEGER NOT NULL,
 players INTEGER NOT NULL, next_peer INTEGER NOT NULL, joinable INTEGER NOT NULL, ip TEXT NOT NULL, made INTEGER NOT NULL,
 expires INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS tag_rooms_expires ON tag_rooms(expires);
CREATE INDEX IF NOT EXISTS tag_rooms_ip ON tag_rooms(ip, expires);
CREATE TABLE IF NOT EXISTS tag_members (who TEXT PRIMARY KEY, room TEXT NOT NULL, peer INTEGER NOT NULL, name TEXT NOT NULL,
 UNIQUE(room, peer));
CREATE TABLE IF NOT EXISTS tag_queue (who TEXT PRIMARY KEY, version INTEGER NOT NULL, wire TEXT NOT NULL, content TEXT NOT NULL,
 rules TEXT NOT NULL, name TEXT NOT NULL, joined INTEGER NOT NULL, expires INTEGER NOT NULL, ip TEXT NOT NULL, claim TEXT);
CREATE INDEX IF NOT EXISTS tag_queue_match ON tag_queue(version, wire, content, rules, joined);
CREATE INDEX IF NOT EXISTS tag_queue_claim ON tag_queue(claim);
CREATE TABLE IF NOT EXISTS tag_inbox (id INTEGER PRIMARY KEY AUTOINCREMENT, who TEXT NOT NULL, room TEXT NOT NULL,
 made INTEGER NOT NULL, event TEXT NOT NULL, body TEXT NOT NULL);
CREATE INDEX IF NOT EXISTS tag_inbox_who ON tag_inbox(who, id);
CREATE INDEX IF NOT EXISTS tag_inbox_room ON tag_inbox(room);
CREATE INDEX IF NOT EXISTS tag_inbox_made ON tag_inbox(made);
