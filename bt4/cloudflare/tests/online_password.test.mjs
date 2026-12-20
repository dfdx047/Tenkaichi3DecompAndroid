import assert from 'node:assert/strict';
import test from 'node:test';
import {DatabaseSync} from 'node:sqlite';
import {OnlineCore} from '../online_core.mjs';
import {createSession} from '../online_auth.mjs';
import {OnlineCoordinator} from '../online_worker.mjs';

const AUTH_SECRET = 'local-password-test-key-'.repeat(4);
const password = 'a test password with spaces!';

function fixture() {
    const db = new DatabaseSync(':memory:');
    const now = Date.now();
    const core = new OnlineCore({
        exec(query, ...args) {
            if (!args.length && !/^(SELECT|PRAGMA table_info)/i.test(query)) {
                db.exec(query);
                return [];
            }
            return db.prepare(query).all(...args);
        },
    }, () => now);
    const storage = {
        transactionSync(fn) {
            db.exec('BEGIN');
            try {
                const data = fn();
                db.exec('COMMIT');
                return data;
            } catch (err) {
                db.exec('ROLLBACK');
                throw err;
            }
        },
    };
    core.run("INSERT INTO online_meta VALUES('admission','open') ON CONFLICT(key) DO UPDATE SET value='open'");
    function user(name) {
        const id = crypto.randomUUID();
        core.run('INSERT INTO online_users VALUES(?,?)', id, now);
        core.command(id, 'nickname_set', {name});
        return id;
    }
    return {core, storage, user};
}

function server() {
    const {core, storage, user} = fixture();
    const worker = Object.assign(Object.create(OnlineCoordinator.prototype), {
        core, ctx: {storage, getWebSockets: () => []}, authTail: Promise.resolve(), env: {AUTH_SECRET},
    });
    function call(path, body, token) {
        return worker.fetch(new Request('https://bt4.example' + path, {
            method: 'POST', body: JSON.stringify(body),
            headers: token ? {Authorization: 'Bearer ' + token} : {},
        })).then(response => response.json());
    }
    return {core, user, call, password: (body, token) => call('/v5/auth/password', body, token)};
}

test('a saved account enrolls in place, keeping its UUID, name, and ranked record', async () => {
    const f = server(), id = f.user('Endry Test');
    f.core.run("INSERT INTO ranked_players VALUES(?,'solo',?,1500,10,2)", id, 'Endry Test');
    const session = await createSession(f.core, id, AUTH_SECRET);
    const token = session.access_token;
    assert.equal((await f.password({action:'resume'}, token)).error, 'AUTH_REQUIRED');
    assert.equal((await f.password({action:'register',name:'Wrong name',password}, token)).error, 'ACCOUNT_NAME_MISMATCH');
    assert.equal((await f.password({action:'register',name:'Endry Test',password}, token)).user.id, id);
    assert.equal((await f.password({action:'resume'}, token)).state, 'ready');
    assert.equal((await f.password({action:'login',name:'endry test',password})).user.id, id);
    assert.equal(f.core.one("SELECT rating FROM ranked_players WHERE user_id=?", id).rating, 1500);
    assert.equal(f.core.name(id), 'Endry Test');
    const storage = f.core.one('SELECT * FROM online_passwords WHERE user_id=?', id);
    assert.match(storage.salt, /^[0-9a-f]{32}$/);
    assert.match(storage.digest, /^[0-9a-f]{64}$/);
    assert.equal(storage.iterations, 100000);
});

test('a new session cannot claim a name that belongs to a different account', async () => {
    const f = server();
    const original = f.user('Another player');
    const guest = await f.call('/v5/auth/start', {});
    const token = guest.access_token;
    assert.equal((await f.password({action:'register',name:'Another player',password})).error, 'AUTH_REQUIRED');
    assert.equal((await f.password({action:'register',name:'another player',password}, token)).error, 'NICKNAME_TAKEN');
    assert.equal(f.core.name(original), 'Another player');
    const account = await f.password({action:'register',name:'Available Name',password}, token);
    assert.equal(account.user.id, guest.user.id);
    assert.equal((await f.password({action:'register',name:'Available Name',password:'replace it'}, token)).error, 'ACCOUNT_ALREADY_REGISTERED');
    const missing = await f.password({action:'login',name:'Does not exist',password});
    const rejected = await f.password({action:'login',name:'Available Name',password:'wrong password'});
    assert.deepEqual(rejected, missing);
    assert.equal(rejected.error, 'AUTH_INVALID_CREDENTIALS');
});

test('legacy clients can refresh a session without OAuth or a password', async () => {
    const f = server();
    const guest = await f.call('/v5/auth/start', {});
    assert.ok(guest.user.id);
    assert.equal((await f.call('/v5/auth/oauth/start', {})).error, 'BAD_REQUEST');
    assert.equal((await f.call('/v5/auth/refresh', {refresh_token:guest.refresh_token})).user.id, guest.user.id);
});

test('both published versions can share a casual room on compatible game data', async () => {
    const f = server(), host = f.user('Host test'), guest = f.user('Guest test');
    const [hostSession, guestSession] = await Promise.all([
        createSession(f.core, host, AUTH_SECRET), createSession(f.core, guest, AUTH_SECRET),
    ]);
    const match = {mode:'duel', wire:'bt4-duel-test', content:'0123456789abcdef', rules:'S'};
    const old = {_client:{version:'0.1.39.6-R3.7',capability:2}};
    const current = {_client:{version:'1.6',capability:2}};
    const api = (op, args, session) => f.call('/v5/api', {op,args}, session.access_token);
    f.core.run("INSERT INTO online_meta VALUES('minimum_client','0.1.39.6-R3.7')");
    const room = await api('create', {...match,...old}, hostSession);
    assert.ok(room.code);
    const incompatible = await api('join', {...match, ...current, code:room.code,content:'0123456789abcdee'}, guestSession);
    assert.equal(incompatible.error, 'INCOMPATIBLE_DATA');
    const joined = await api('join', {...match,...current,code:room.code}, guestSession);
    assert.equal(joined.generation, room.generation);
    assert.equal(joined.members.length, 2);
    f.core.run("UPDATE online_meta SET value='1.6' WHERE key='minimum_client'");
    const blocked = await api('create', {...match,...old}, hostSession);
    assert.equal(blocked.error, 'UPDATE_REQUIRED');
});

test('ranked 2.0 retains the compatibility gate for older clients', async () => {
    const f = server(), id = f.user('Ranked test');
    const session = await createSession(f.core, id, AUTH_SECRET);
    f.core.run("INSERT INTO online_meta VALUES('ranked_v2','1') ON CONFLICT(key) DO UPDATE SET value='1'");
    const body = {op:'ranked_queue',args:{mode:'duel',wire:'bt4-duel-test:result2',content:'0123456789abcdef',
        rules:'S',ruleset:'solo',abandonment_version:2,_client:{version:'0.1.39.6-R3.7',capability:2}}};
    assert.equal((await f.call('/v5/api',body,session.access_token)).error,'UPDATE_REQUIRED');
});
