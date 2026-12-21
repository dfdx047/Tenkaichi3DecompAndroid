import {createSession} from './online_auth.mjs';

export const PASSWORD_SCHEMA = `
CREATE TABLE IF NOT EXISTS online_passwords(
    user_id TEXT PRIMARY KEY,
    salt TEXT NOT NULL,
    digest TEXT NOT NULL,
    iterations INTEGER NOT NULL
);
`;

export function accountName(value) {
    if (typeof value !== 'string') return '';
    const name = value.normalize('NFKC').trim();
    if (!name || new TextEncoder().encode(name).length > 19 || /\p{Cc}/u.test(name) ||
        name.toLocaleLowerCase('en-US') === 'player') return '';
    return name;
}

// Cloudflare production caps Web Crypto PBKDF2 at 100,000 rounds. Use a
// server-held HMAC key so a database export alone cannot verify guesses.
const iterations = 100000;
const hex = bytes => [...bytes].map(value => value.toString(16).padStart(2, '0')).join('');
const unhex = value => Uint8Array.from(value.match(/../g), pair => parseInt(pair, 16));
const fixedTimeEqual = (a, b) => {
    let diff = 0;
    for (let i = 0; i < 64; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
    return diff === 0;
};

async function digest(password, salt, rounds, secret) {
    const encoder = new TextEncoder();
    const raw = encoder.encode(password);
    const pepper = await crypto.subtle.importKey('raw', encoder.encode(secret),
        {name: 'HMAC', hash: 'SHA-256'}, false, ['sign']);
    const input = rounds === iterations
        ? await crypto.subtle.sign('HMAC', pepper, encoder.encode('bt4-password-v1:' + password))
        : raw;
    const key = await crypto.subtle.importKey('raw', input, 'PBKDF2', false, ['deriveBits']);
    return hex(new Uint8Array(await crypto.subtle.deriveBits({
        name: 'PBKDF2', salt: unhex(salt), iterations: rounds, hash: 'SHA-256',
    }, key, 256)));
}

export async function passwordAccount(core, storage, secret, body, user) {
    const action = body?.action;
    const name = accountName(body?.name);
    const password = body?.password;
    if (action !== 'login' && action !== 'register') throw new Error('BAD_REQUEST');
    if ((action === 'register' && !name) || typeof password !== 'string' ||
        password.length < 8 || new TextEncoder().encode(password).length > 128) {
        throw new Error(action === 'register' ? 'INVALID_CREDENTIALS' : 'AUTH_INVALID_CREDENTIALS');
    }
    if (action === 'login') {
        const saved = core.one(`SELECT p.* FROM online_names n JOIN online_passwords p ON p.user_id=n.user_id
            WHERE n.normalized=?`, name.toLocaleLowerCase('en-US'));
        const actual = await digest(password, saved?.salt ?? '0'.repeat(32), saved?.iterations ?? iterations, secret);
        if (!fixedTimeEqual(actual, saved?.digest ?? '0'.repeat(64)) || !saved) throw new Error('AUTH_INVALID_CREDENTIALS');
        if (core.banReason(saved.user_id) !== null) throw new Error('ACCOUNT_BANNED');
        return createSession(core, saved.user_id, secret);
    }
    if (!user) throw new Error('AUTH_REQUIRED');
    if (core.banReason(user) !== null) throw new Error('ACCOUNT_BANNED');
    const salt = hex(crypto.getRandomValues(new Uint8Array(16)));
    const hash = await digest(password, salt, iterations, secret);
    storage.transactionSync(() => {
        if (core.one('SELECT user_id FROM online_passwords WHERE user_id=?', user)) throw new Error('ACCOUNT_ALREADY_REGISTERED');
        const current = core.name(user);
        if (current && current.toLocaleLowerCase('en-US') !== name.toLocaleLowerCase('en-US')) {
            throw new Error('ACCOUNT_NAME_MISMATCH');
        }
        if (!current) core.command(user, 'nickname_set', {name});
        core.run('INSERT INTO online_passwords VALUES(?,?,?,?)', user, salt, hash, iterations);
    });
    return createSession(core, user, secret);
}
