import {disallowedRequest,disallowedClient} from './online_access.mjs';
import {OnlineCore,clientAtLeast} from './online_core.mjs';
import {regionGroup} from './ranked_v2.mjs';
import {verifyAccess,legacyProof,legacyBootstrap,createSession,sha256} from './online_auth.mjs';
import {roomTurn} from './online_turn.mjs';
import {accountName, passwordAccount} from './online_password.mjs';
import {importRows} from './online_migration.mjs';
import {launchRanked,resetRanked,rankedMonthEnd,monthlyRanked} from './ranked_seasons.mjs';
import {fulfillProfilePass,grantProfilePass,profileAnimationRequestLimit} from './online_profile_cards.mjs';
import {diosTubeRecordLimit,diosTubePreviewLimit} from './dios_tube.mjs';
import {applyProfileWebhook,profileCheckout,profileCheckoutEnabled,verifyProfileWebhook} from './online_profile_checkout.mjs';

import {applyKofiPayment,kofiCheckout,kofiEnabled,kofiPage} from './online_profile_kofi.mjs';

const json=(body,status=200)=>Response.json(body,{status,headers:{'Cache-Control':'no-store'}});
async function readText(request,limit){
    const reader=request.body?.getReader();if(!reader)return '';
    let total=0;const chunks=[];
    while(true){const r=await reader.read();if(r.done)break;total+=r.value.length;if(total>limit){await reader.cancel();throw new Error('BAD_REQUEST');}chunks.push(r.value);}
    const body=new Uint8Array(total);let offset=0;for(const c of chunks){body.set(c,offset);offset+=c.length;}
    return new TextDecoder('utf-8',{fatal:true,ignoreBOM:true}).decode(body);
}
async function readJson(request,limit=24576){return JSON.parse(await readText(request,limit)||'{}');}
const bearer=request=>(request.headers.get('Authorization')||'').replace(/^Bearer /,'');
function safeEqual(a,b){if(typeof a!=='string'||typeof b!=='string'||a.length!==b.length)return false;let mismatch=0;for(let n=0;n<a.length;n++)mismatch|=a.charCodeAt(n)^b.charCodeAt(n);return !mismatch;}
const ADMIT=new Set(['create','join','queue','ranked_queue']);

export class OnlineCoordinator {
    constructor(ctx,env){
        this.ctx=ctx;this.env=env;this.core=new OnlineCore(ctx.storage.sql);
        this.authTail=Promise.resolve();this.turnPending=new Map();
        ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair('ping','pong'));
        ctx.blockConcurrencyWhile(async()=>{
            const now=Date.now(),next=monthlyRanked(this.core)?Math.min(now+600000,rankedMonthEnd(now)):now+600000;
            const alarm=await ctx.storage.getAlarm();if(alarm===null||alarm>next)await ctx.storage.setAlarm(next);
        });
    }
    budget(subject,operation,maximum=120){
        const minute=Math.floor(Date.now()/60000);
        const row=this.core.one('INSERT INTO online_budgets VALUES(?,?,?,1) ON CONFLICT(subject,operation,minute) DO UPDATE SET n=n+1 RETURNING n',subject,operation,minute);
        if(row.n>maximum)throw new Error('RATE_LIMITED');
    }
    async user(request){return verifyAccess(bearer(request),this.env.AUTH_SECRET);}
    async execute(user,op,args,region=''){
        const reason=this.core.banReason(user);
        if(reason!==null){
            if(op==='nickname_get')return {state:'banned',reason};
            return {error:'ACCOUNT_BANNED',reason};
        }
        if(op==='profile_checkout'){
            this.budget(user,op,3);
            if(!this.core.name(user)||
                this.core.one("SELECT 1 n FROM online_legacy WHERE table_name='banned_users' AND json_extract(body,'$.user_id')=? LIMIT 1",user))
                throw new Error('ACCOUNT_UNAVAILABLE');
            if (kofiEnabled(this.env)) return this.ctx.storage.transactionSync(()=>kofiCheckout(this.core,this.env,user));
            return profileCheckout(this.env,user);
        }
        if(op!=='turn_credentials')return this.dispatch(user,op,args,region);
        const member=this.core.member(user);if(!member||member.generation!==args?.generation)throw new Error('NOT_A_MEMBER');
        const cached=this.core.one('SELECT body,expires FROM online_turn WHERE user_id=? AND generation=?',user,member.generation);
        if(cached&&cached.expires>Date.now()+120000)return JSON.parse(cached.body);
        const id=user+':'+member.generation;if(this.turnPending.has(id))return this.turnPending.get(id);
        this.budget(user,'turn_credentials',4);
        const pending=(async()=>{
            const result=await roomTurn(this.env);
            const current=this.core.member(user);if(!current||current.generation!==member.generation)throw new Error('NOT_A_MEMBER');
            this.core.run('INSERT INTO online_turn VALUES(?,?,?,?) ON CONFLICT(user_id,generation) DO UPDATE SET body=excluded.body,expires=excluded.expires',user,member.generation,JSON.stringify(result),result.expires_at*1000);
            return result;
        })().finally(()=>this.turnPending.delete(id));
        this.turnPending.set(id,pending);return pending;
    }
    dispatch(user,op,args,region){
        if(ADMIT.has(op)&&disallowedClient(args?._client))throw new Error('CLIENT_NOT_ALLOWED');
        const committed=this.ctx.storage.transactionSync(()=>{
            this.budget(user,op,op==='signal'?300:op==='lease'||op==='get'?120:op==='profile_media_save'?8:60);
            if(ADMIT.has(op)&&this.core.one("SELECT value FROM online_meta WHERE key='admission'")?.value!=='open')throw new Error('MIGRATION_IN_PROGRESS');
            const minimum=this.core.one("SELECT value FROM online_meta WHERE key='minimum_client'")?.value;
            if(ADMIT.has(op)&&minimum&&(!clientAtLeast(args?._client?.version,minimum)||args?._client?.capability!==2))throw new Error('UPDATE_REQUIRED');
            const reply=this.core.command(user,op,args,region);
            if(op==='profile_card_get'||op==='profile_card_save'||op==='profile_media_save')
                reply.checkout_available=kofiEnabled(this.env)||(profileCheckoutEnabled(this.env)&&!!this.env.STRIPE_PROFILE_RETURN_URL);
            return {reply,events:this.core.events};
        });
    if (committed.events.length) {
      const byUser = /* @__PURE__ */ new Map();
      for (const e of committed.events) {
        const list = byUser.get(e.user);
        if (list) list.push(e);
        else byUser.set(e.user, [e]);
      }
      for (const ws of this.ctx.getWebSockets()) {
        const u = ws.deserializeAttachment()?.user;
        const list = u && byUser.get(u);
        if (!list) continue;
        for (const e of list) try {
          ws.send(JSON.stringify({ event: e.event, body: e.body }));
        } catch {
        }
      }
    }
        return committed.reply;
    }
    async auth(path,body,ip){
        // All token rotations are serialized across awaits; one refresh token can be consumed only once.
        const previous=this.authTail;let release;this.authTail=new Promise(resolve=>release=resolve);await previous;
        try{
            this.budget(ip,'auth',600);let user,oldHash=null;
            if(path==='/v5/auth/refresh'){
                if(typeof body.refresh_token!=='string'||body.refresh_token.length>256)throw new Error('AUTH_REQUIRED');
                oldHash=await sha256(body.refresh_token);user=this.core.one('SELECT user_id FROM online_sessions WHERE hash=? AND expires>?',oldHash,Date.now())?.user_id;
                if(!user)throw new Error('AUTH_REQUIRED');
                this.budget(user,'auth_refresh',30);
            }else if(path==='/v5/auth/exchange'){
                const subject=await legacyProof(body.source,body.access_token);
                const alias=this.core.one('SELECT user_id FROM online_aliases WHERE source=? AND subject=?',body.source,subject);
                if(alias)user=alias.user_id;
                else{
                    // Accounts created while the old service drained prove
                    // ownership with its Auth API, never a submitted player ID.
              let profile = null;
          try { profile = await legacyBootstrap(body.source, body.access_token); } catch (err) { profile = null; }
          const cutTo = (s, maxBytes) => { let out = "", n = 0; for (const ch of s) { const w = new TextEncoder().encode(ch).length; if (n + w > maxBytes) break; out += ch; n += w; } return out; };
          this.ctx.storage.transactionSync(() => {
            this.core.run("INSERT OR IGNORE INTO online_users VALUES(?,?)", subject, Date.now());
            this.core.run("INSERT INTO online_aliases VALUES(?,?,?) ON CONFLICT(source,subject) DO NOTHING", body.source, subject, subject);
            let finalName = null;
            const wanted = profile && typeof profile.name === "string" ? profile.name.normalize("NFKC").trim() : "";
            if (wanted.length) {
              const stem = cutTo(wanted, 16);
              const candidates = [wanted, ...[2, 3, 4, 5, 6, 7, 8, 9].map((i) => stem + "~" + i)];
              for (const cand of candidates) {
                try { this.core.command(subject, "nickname_set", { name: cand }); finalName = cand; break; }
                catch (err) { if (!(err instanceof Error && (err.message === "NICKNAME_TAKEN" || err.message === "INVALID_NICKNAME"))) throw err; }
              }
            }
            const r = profile && profile.ranked && typeof profile.ranked === "object" ? profile.ranked : null;
            if (!monthlyRanked(this.core) && body.source === "secondary" && r && Number.isInteger(r.rating) && r.rating >= 0 && r.rating <= 1e5 && Number.isInteger(r.wins) && Number.isInteger(r.losses))
              this.core.run("INSERT OR IGNORE INTO ranked_players VALUES(?,'solo',?,?,?,?)", subject, finalName ?? cutTo(wanted, 19), r.rating, r.wins, r.losses);
          });
          user=subject;

                }
            }else{
                if(this.core.one("SELECT value FROM online_meta WHERE key='admission'")?.value!=='open')throw new Error('MIGRATION_IN_PROGRESS');
                user=crypto.randomUUID();this.core.run('INSERT INTO online_users VALUES(?,?)',user,Date.now());
            }
            return await createSession(this.core,user,this.env.AUTH_SECRET,oldHash,path==='/v5/auth/refresh'?body.refresh_token:null);
        }finally{release();}
    }
    async fetch(request){
        if(disallowedRequest(request))return json({error:'CLIENT_NOT_ALLOWED'},403);
        const url=new URL(request.url),path=url.pathname;
        const region=regionGroup(request.cf?.continent);
        try{
            if(path.startsWith('/v5/profile/kofi/')){
                if(!kofiEnabled(this.env))return json({error:'NOT_FOUND'},404);
                if(path==='/v5/profile/kofi/webhook'&&request.method==='POST'){
                    const raw=await readText(request,65536);
                    let event;
                    try { event=JSON.parse(new URLSearchParams(raw).get('data')); }
                    catch { return json({error:'BAD_PROFILE_PAYMENT'},400); }
                    if(!safeEqual(event?.verification_token,this.env.KOFI_PROFILE_TOKEN))return json({error:'AUTH_REQUIRED'},401);
                    this.ctx.storage.transactionSync(()=>applyKofiPayment(this.core,event));
                    return json({received:true});
                }
                if(request.method==='GET'){
                    return kofiPage(this.core,path.slice('/v5/profile/kofi/'.length),request.headers.get('Accept-Language')||'')||
                        json({error:'NOT_FOUND'},404);
                }
                return json({error:'NOT_FOUND'},404);
            }
            if(path==='/v5/profile/payment-webhook'){
                if(request.method!=='POST'||!profileCheckoutEnabled(this.env))return json({error:'NOT_FOUND'},404);
                const raw=await readText(request,65536);
                const event=await verifyProfileWebhook(this.env.STRIPE_PROFILE_WEBHOOK_SECRET,request.headers.get('Stripe-Signature'),raw,Date.now());
                this.ctx.storage.transactionSync(()=>applyProfileWebhook(this.core,this.env,event));
                return json({received:true});
            }
            if(path==='/v5/health')return json({service:'BT4decomp Online',schema:5,admission:this.core.one("SELECT value FROM online_meta WHERE key='admission'")?.value||'closed'});
            if(path.startsWith('/v5/admin/')){
                const releaseAdmin=this.env.RELEASE_ADMIN_SECRET&&safeEqual(bearer(request),this.env.RELEASE_ADMIN_SECRET);
                if(!releaseAdmin&&(!this.env.ADMIN_SECRET||!safeEqual(bearer(request),this.env.ADMIN_SECRET)))return json({error:'AUTH_REQUIRED'},401);
                const body=await readJson(request,1048576);
                if(path==='/v5/admin/online-ban'&&request.method==='POST'){
                    if(!this.env.ADMIN_SECRET||!safeEqual(bearer(request),this.env.ADMIN_SECRET))return json({error:'AUTH_REQUIRED'},401);
                    if(body.state==='banned')return json(this.ctx.storage.transactionSync(()=>this.core.setBan(body)));
                    if(body.state==='unbanned'){
                        if(typeof body.user!=='string')throw new Error('BAD_ACCOUNT');
                        this.core.run('DELETE FROM online_sanctions WHERE user_id=?',body.user);
                        return json({state:'unbanned'});
                    }
                    throw new Error('BAD_REQUEST');
                }
                if(path==='/v5/admin/ranked-v2'&&request.method==='POST'){
                    if(typeof body.enabled!=='boolean')throw new Error('BAD_REQUEST');
                    this.ctx.storage.transactionSync(()=>{
                        const active=this.core.one("SELECT value FROM online_meta WHERE key='ranked_v2'")?.value==='1';
                        if(active!==body.enabled){
                            this.core.run("INSERT INTO online_meta VALUES('ranked_v2',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",body.enabled?'1':'0');
                            this.core.run("DELETE FROM online_queue WHERE wire LIKE 'ranked-v1:%'");
                        }
                    });
                    return json({enabled:body.enabled,applies_to:'new_matches'});
                }
                if(path==='/v5/admin/profile-pass'&&request.method==='POST'){
                    if(!this.env.ADMIN_SECRET||!safeEqual(bearer(request),this.env.ADMIN_SECRET))
                        return json({error:'AUTH_REQUIRED'},401);
                    return json(this.ctx.storage.transactionSync(()=>fulfillProfilePass(this.core,body)));
                }
                if (path === '/v5/admin/costumes' && request.method === 'GET') {
                    if (!this.env.ADMIN_SECRET || !safeEqual(bearer(request), this.env.ADMIN_SECRET))
                        return json({error:'AUTH_REQUIRED'},401);
                    return json(this.core.costumeAdministration(new URL(request.url).searchParams.get('query')));
                }
                if (path === '/v5/admin/costume-grant' && request.method === 'POST') {
                    if (!this.env.ADMIN_SECRET || !safeEqual(bearer(request), this.env.ADMIN_SECRET))
                        return json({error:'AUTH_REQUIRED'},401);
                    return json(this.ctx.storage.transactionSync(() => this.core.setCostumeAccess(body)));
                }
                if(path==='/v5/admin/profile-grant'&&request.method==='POST'){
                    if(!this.env.ADMIN_SECRET||!safeEqual(bearer(request),this.env.ADMIN_SECRET))
                        return json({error:'AUTH_REQUIRED'},401);
                    return json(this.ctx.storage.transactionSync(()=>grantProfilePass(this.core,body)));
                }
                if(path==='/v5/admin/profile-media-remove'&&request.method==='POST'){
                    if(!this.env.ADMIN_SECRET||!safeEqual(bearer(request),this.env.ADMIN_SECRET))
                        return json({error:'AUTH_REQUIRED'},401);
                    if(typeof body.id!=='string'||!/^[0-9a-f-]{36}$/.test(body.id))throw new Error('BAD_PROFILE_MEDIA');
                    this.core.run('DELETE FROM online_profile_media WHERE id=?',body.id);
                    this.core.run('DELETE FROM online_profile_banner_motion WHERE id=?',body.id);
                    return json({removed:true});
                }
                if(path==='/v5/admin/ranked-audit')return json({
                    configuration:this.core.rows("SELECT key,value FROM online_meta WHERE key IN ('ranked_scoring','ranked_monthly_reset','ranked_weekly_reset','ranked_season','ranked_epoch_ms','ranked_paused','ranked_abandonment_v2','admission','minimum_client') ORDER BY key"),
                    users:this.core.one('SELECT count(*) n FROM online_users').n,
                    names:this.core.one('SELECT count(*) n FROM online_names').n,
                    scores:this.core.one('SELECT count(*) n,min(rating) minimum,max(rating) maximum,sum(rating) total FROM ranked_players'),
                    matches:this.core.one('SELECT count(*) n FROM ranked_matches').n,
                    history:this.core.one('SELECT count(*) n FROM ranked_history').n,
                    resets:this.core.rows('SELECT id,applied,old_season,new_season,reason FROM ranked_resets ORDER BY applied DESC LIMIT 5'),
                    next_reset_at:monthlyRanked(this.core)?new Date(rankedMonthEnd(Date.now())).toISOString():null
                });
                if(path==='/v5/admin/release-snapshot'){
                    if(!releaseAdmin)return json({error:'AUTH_REQUIRED'},401);
                    const allowed=new Set(['online_users','online_names','online_meta','ranked_players','ranked_matches','ranked_reports','ranked_history','ranked_streaks','ranked_streak_matches','ranked_weekly','ranked_reviews','ranked_resets','ranked_reset_players','ranked_collections','ranked_rock_finds','quick_rock_finds']);
                    if(!allowed.has(body.table)||!Number.isSafeInteger(body.offset)||body.offset<0)throw new Error('BAD_REQUEST');
                    return json({table:body.table,offset:body.offset,rows:this.core.rows(`SELECT * FROM ${body.table} ORDER BY rowid LIMIT 500 OFFSET ?`,body.offset)});
                }
                if(path==='/v5/admin/import'||path==='/v5/admin/sync'){
                    if(await sha256(JSON.stringify(body.rows))!==body.digest)throw new Error('IMPORT_CHECKSUM');
                    return json(this.ctx.storage.transactionSync(()=>importRows(this.core,body,path.endsWith('/sync'))));
                }
                if(path==='/v5/admin/inventory')return json({names:this.core.one('SELECT count(*) n FROM online_names').n,users:this.core.one('SELECT count(*) n FROM online_users').n,
                    ratings:this.core.one('SELECT count(*) n FROM ranked_players').n,imports:this.core.rows('SELECT source,table_name,count(*) n FROM online_legacy GROUP BY source,table_name'),
                    rooms:this.core.one('SELECT count(*) n FROM online_rooms').n,
                    match_characters:{ranked:this.core.one('SELECT count(*) n FROM ranked_matches WHERE chars IS NOT NULL').n,
                        casual:this.core.one("SELECT count(*) n FROM online_legacy WHERE source='cloudflare' AND table_name='online_matches'").n}});
                if(path==='/v5/admin/admission'&&['open','closed'].includes(body.state)){
                    if(body.minimum){if(!clientAtLeast(body.minimum,body.minimum))throw new Error('BAD_VERSION');this.core.run("INSERT INTO online_meta VALUES('minimum_client',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",body.minimum);}
                    this.core.run("INSERT INTO online_meta VALUES('admission',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",body.state);return json({state:body.state});
                }
                if(path==='/v5/admin/ranked'&&['paused','open'].includes(body.state)){
                    this.core.run("INSERT INTO online_meta VALUES('ranked_paused',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",body.state==='paused'?'1':'0');return json({state:body.state});
                }
                if(path==='/v5/admin/ranked-abandonment'&&request.method==='POST'){
                    if(typeof body.enabled!=='boolean')throw new Error('BAD_REQUEST');
                    this.ctx.storage.transactionSync(()=>{
                        const wasEnabled=this.core.one("SELECT value FROM online_meta WHERE key='ranked_abandonment_v2'")?.value==='1';
                        this.core.run("INSERT INTO online_meta VALUES('ranked_abandonment_v2',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",body.enabled?'1':'0');
                        if(body.enabled&&!wasEnabled)this.core.run("DELETE FROM online_queue WHERE wire LIKE 'ranked-v1:%'");
                    });
                    return json({enabled:body.enabled,penalty:100,grace_seconds:45,applies_to:'new_matches'});
                }
                if(path==='/v5/admin/ranked-scoring'&&['elo','streak'].includes(body.scoring)){
                    if(monthlyRanked(this.core)&&body.scoring!=='streak')throw new Error('RANKED_ALREADY_LAUNCHED');
                    this.core.run("INSERT INTO online_meta VALUES('ranked_scoring',?) ON CONFLICT(key) DO UPDATE SET value=excluded.value",body.scoring);
                    return json({scoring:body.scoring});
                }
                if(path==='/v5/admin/ranked-launch'&&request.method==='POST'){
                    const result=this.ctx.storage.transactionSync(()=>launchRanked(this.core,body));
                    await this.ctx.storage.setAlarm(Math.min(Date.now()+600000,rankedMonthEnd(Date.now())));
                    return json(result);
                }
                if(path==='/v5/admin/ranked-reset'&&request.method==='POST'){
                    const result=this.ctx.storage.transactionSync(()=>resetRanked(this.core,body));
                    return json(result);
                }
                return json({error:'BAD_REQUEST'},400);
            }
      if (path.startsWith("/v5/panel/")) {
        if (!this.env.PANEL_SECRET || !safeEqual(bearer(request), this.env.PANEL_SECRET)) return json({ error: "AUTH_REQUIRED" }, 401);
        this.budget("panel", "panel", 600);
        if (request.method !== "POST") return json({ error: "BAD_REQUEST" }, 400);
        let panelSql = "";
        try {
          const panelBody = await readJson(request, 262144);
          panelSql = typeof panelBody.sql === "string" ? panelBody.sql.trim() : "";
        } catch {
          return json({ error: "BAD_REQUEST" }, 400);
        }
        if (!panelSql || panelSql.length > 16384) return json({ error: "BAD_REQUEST" }, 400);
        const bare = panelSql.replace(/--[^\n]*|\/\*[\s\S]*?\*\//g, " ");
        if (path === "/v5/panel/sql") {
          if (!/^(select|with)\b/i.test(bare)) return json({ error: "READ_ONLY" }, 400);
          if (/;(?![\s;]*$)/.test(bare) || /\b(insert|update|delete|drop|alter|create|attach|detach|pragma|vacuum|reindex)\b/i.test(bare)) return json({ error: "READ_ONLY" }, 400);
          if (!/\blimit\b/i.test(bare)) panelSql += " LIMIT 5000";
          try {
            return json({ rows: this.core.rows(panelSql) });
          } catch (e2) {
            return json({ error: "BAD_SQL", msg: e2 instanceof Error ? e2.message : String(e2) }, 400);
          }
        }
        if (path === "/v5/panel/exec") {
          if (/^(select|with)\b/i.test(bare) || /;(?![\s;]*$)/.test(bare) || /\b(attach|detach|pragma|vacuum|reindex)\b/i.test(bare)) return json({ error: "FORBIDDEN" }, 400);
          try {
            const cursor = this.core.sql.exec(panelSql);
            return json({ changes: cursor.rowsWritten ?? 0 });
          } catch (e2) {
            return json({ error: "BAD_SQL", msg: e2 instanceof Error ? e2.message : String(e2) }, 400);
          }
        }
        return json({ error: "BAD_REQUEST" }, 400);
      }
            if (path === '/v5/auth/password' && request.method === 'POST') {
                const body = await readJson(request, 1024);
                this.budget(request.headers.get('CF-Connecting-IP') || 'local', 'password', 12);
                if (body?.action === 'resume') {
                    const user = await this.user(request);
                    if (!user || !this.core.one('SELECT 1 ok FROM online_passwords WHERE user_id=?', user)) {
                        throw new Error('AUTH_REQUIRED');
                    }
                    if (this.core.banReason(user) !== null) throw new Error('ACCOUNT_BANNED');
                    return json({state:'ready'});
                }
                const user = body?.action === 'register' ? await this.user(request) : null;
                const bucket = accountName(body?.name).toLocaleLowerCase('en-US');
                if (bucket && body?.action === 'login') this.budget(await sha256(bucket), 'password_login', 10);
                return json(await passwordAccount(this.core, this.ctx.storage, this.env.AUTH_SECRET, body, user));
            }
            if(path.startsWith('/v5/auth/')){
                if(request.method!=='POST'||!['/v5/auth/start','/v5/auth/exchange','/v5/auth/refresh'].includes(path))return json({error:'BAD_REQUEST'},400);
                return json(await this.auth(path,await readJson(request),request.headers.get('CF-Connecting-IP')||'local'));
            }
            if(path==='/v5/socket'){
                if(request.headers.get('Upgrade')?.toLowerCase()!=='websocket')return json({error:'WEBSOCKET_REQUIRED'},426);
                this.budget(request.headers.get('CF-Connecting-IP')||'local','ws',600);
                const pair=new WebSocketPair(),client=pair[0],server=pair[1];
                this.ctx.acceptWebSocket(server);server.serializeAttachment({user:null,expires:Date.now()+10000,region});
                return new Response(null,{status:101,webSocket:client});
            }
            const user=await this.user(request);if(!user)return json({error:'AUTH_REQUIRED'},401);
            if(path==='/v5/dios-tube/replay'&&request.method==='POST'){
                const body=await readJson(request,diosTubeRecordLimit+128);
                if(body.op!=='dios_tube_submit'&&body.op!=='dios_tube_fetch')throw new Error('BAD_REQUEST');
                return json(await this.execute(user,body.op,body.args));
            }
            if(path==='/v5/dios-tube/preview'&&request.method==='POST'){
                const body=await readJson(request,diosTubePreviewLimit+256);
                if(body.op!=='dios_tube_preview_save'&&body.op!=='dios_tube_preview_get')throw new Error('BAD_REQUEST');
                return json(await this.execute(user,body.op,body.args));
            }
            if(path==='/v5/profile/media'&&request.method==='POST'){
                const body=await readJson(request,profileAnimationRequestLimit+128);
                if(body.op!=='profile_media_save'&&body.op!=='profile_media_get')throw new Error('BAD_REQUEST');
                return json(await this.execute(user,body.op,body.args));
            }
            const body=await readJson(request);
            if(path==='/v5/api'&&request.method==='POST')return json(await this.execute(user,body.op,body.args,region));
            return json({error:'BAD_REQUEST'},400);
        }catch(e){const allowed=/^(AUTH_|BAD_|INVALID_|IMPORT|PROFILE_|MIGRATION_|NICKNAME_|NOT_|ROOM_|RATE_|ALREADY_|INCOMPATIBLE_|RANKED_|RESULT_|ACCOUNT_|UPDATE_|REPLAY_)/.test(e.message);
            return json({error:allowed?e.message:'SERVICE_UNAVAILABLE'},e.message==='AUTH_REQUIRED'?401:e.message==='RATE_LIMITED'?429:400);}
    }
    async webSocketMessage(ws,message){
        let data;
        try{
            if(typeof message!=='string'||new TextEncoder().encode(message).length>24576){ws.close(1009,'Message too large');return;}
            data=JSON.parse(message);const session=ws.deserializeAttachment();
            if(data.op==='authenticate'){
                const user=await verifyAccess(data.access_token,this.env.AUTH_SECRET);if(!user){ws.close(1008,'Authentication required');return;}
                // Re-accepting a socket is not supported: tag it via a serialized attachment and filter broadcasts.
                ws.serializeAttachment({user,expires:Date.now()+900000,region:session?.region??''});ws.send(JSON.stringify({event:'bt4.ready',body:{}}));return;
            }
            if(!session?.user||session.expires<Date.now()){ws.close(1008,'Authentication expired');return;}
            if(!Number.isSafeInteger(data.serial)||!Number.isInteger(data.consumer)||data.consumer<0||data.consumer>5)throw new Error('BAD_REQUEST');
            const reply=await this.execute(session.user,data.op,data.args||{},session.region);
            ws.send(JSON.stringify({event:'reply',serial:data.serial,consumer:data.consumer,body:reply}));
        }catch(e){try{ws.send(JSON.stringify({event:'reply',serial:data?.serial,consumer:data?.consumer,body:{error:/^[A-Z_]+$/.test(e.message)?e.message:'BAD_REQUEST'}}));}catch{}}
    }
    webSocketClose(){} webSocketError(){}
    async alarm(){
        this.ctx.storage.transactionSync(()=>{
            this.core.prune();this.core.run('DELETE FROM online_budgets WHERE minute<?',Math.floor(Date.now()/60000)-5);
            this.core.run('DELETE FROM online_turn WHERE expires<=?',Date.now());
        });
    if (this.core.events.length) {
      const byUser = /* @__PURE__ */ new Map();
      for (const e of this.core.events) {
        const list = byUser.get(e.user);
        if (list) list.push(e);
        else byUser.set(e.user, [e]);
      }
      for (const ws of this.ctx.getWebSockets()) {
        const u = ws.deserializeAttachment()?.user;
        const list = u && byUser.get(u);
        if (!list) continue;
        for (const e of list) try {
          ws.send(JSON.stringify({ event: e.event, body: e.body }));
        } catch {
        }
      }
    }
        await this.ctx.storage.setAlarm(monthlyRanked(this.core)?Math.min(Date.now()+600000,rankedMonthEnd(Date.now())):Date.now()+600000);
    }
}
export default {
    async fetch(request,env){
        if(disallowedRequest(request))return json({error:'CLIENT_NOT_ALLOWED'},403);
        const path=new URL(request.url).pathname;if(!path.startsWith('/v5/'))return json({error:'NOT_FOUND'},404);
        if(path==='/v5/panel/legacy/sql'||path==='/v5/panel/legacy/exec'){
            if(request.method!=='POST'||!env.PANEL_SECRET||!safeEqual(bearer(request),env.PANEL_SECRET))return json({error:'AUTH_REQUIRED'},401);
            if(!env.LEGACY)return json({error:'SERVICE_UNAVAILABLE'},503);
            return env.LEGACY.fetch(new Request('https://legacy.internal'+path.replace('/legacy',''),request));
        }
        if(path==='/v5/panel/turn'){
            if(request.method!=='POST'||!env.PANEL_SECRET||!safeEqual(bearer(request),env.PANEL_SECRET))return json({error:'AUTH_REQUIRED'},401);
            try{return json(await roomTurn(env));}
            catch(e){return json({error:'TURN_FAIL',msg:e instanceof Error?e.message:String(e)},502);}
        }
        try{return await env.ONLINE.get(env.ONLINE.idFromName(env.COORDINATOR_ID||'bt4-online-authority-v5'),{locationHint:'sam'}).fetch(request);}
        catch(doErr){return json({do_error:String(doErr&&doErr.stack||doErr).slice(0,1500)},500);}
    }
};
