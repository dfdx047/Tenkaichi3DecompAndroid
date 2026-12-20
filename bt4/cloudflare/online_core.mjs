import {ONLINE_SCHEMA} from './online_schema.mjs';
import {DIOS_TUBE_SCHEMA,diosTubeCommand,diosTubeRecordLimit,diosTubePreviewLimit,pruneDiosTubePreviews} from './dios_tube.mjs';
import {activateExistingDonors,getProfileMedia,ownProfileCard,profileAnimationRequestLimit,profileCard,saveProfileMedia} from './online_profile_cards.mjs';
import {migrateCharacters,characterSelection,saveRankedCharacters,mirrorRanked,reportOnlineMatch,voteRankedFighters,settleRankedMastery,rankedMasteryTop,rankedOwnMastery,queueRankedFighter,pairRankedFighters} from './online_characters.mjs';
import {rankedV2,searchPreference,acceptsOpponent,opponentDistance,scoreRankedWinner,FILTER_TIMEOUT_MS} from './ranked_v2.mjs';
import {advanceRankedMonth,rankedCollection,rankedMonthAt,rankedMonthEnd,monthlyRanked} from './ranked_seasons.mjs';
import {claimRankedRock,claimQuickRock,RANKED_ROCK_WIRE,rollRankedRock,rollQuickRock} from './ranked_rocks.mjs';
import {admitAbandonment,abandonmentEnabled,abandonmentProof,confirmAbandonment,confirmedAbandonment,eloForfeitReward,ABANDONMENT_PENALTY,ABANDONMENT_GRACE_MS} from './ranked_abandonment.mjs';
const bytes=s=>new TextEncoder().encode(s).length;
const error=code=>{throw new Error(code);};
const UUID=/^[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12}$/;
const ROOM_LEASE_MS=60*60*1000;
const exclusiveCostumes = Object.freeze([
    {id:'gohan-black-saiyaman', name:'Traje negro de Saiyaman'},
    {id:'videl-great-saiyawoman', name:'Gran Saiyamana'},
]);

export function clientAtLeast(actual,minimum){
    const parse=v=>typeof v==='string'&&v.match(/^(\d+)\.(\d+)(?:\.(\d+)(?:\.(\d+))?)?(?:-R(\d+)(?:\.(\d+))?)?$/);
    const a=parse(actual),b=parse(minimum);if(!a||!b)return false;
    for(let i=1;i<=6;i++){const x=Number(a[i]||0),y=Number(b[i]||0);if(!Number.isSafeInteger(x)||!Number.isSafeInteger(y))return false;if(x!==y)return x>y;}
    return true;
}
export function seasonAt(now){
    // Argentina, UTC-3: the legacy board rolls over Sunday at 23:59, points persist.
    const shifted=now-3*3600000+60000, d=new Date(shifted);
    const start=Date.UTC(d.getUTCFullYear(),d.getUTCMonth(),d.getUTCDate()-(d.getUTCDay()+6)%7-1);
    return new Date(start).toISOString().slice(0,10);
}
export class OnlineCore {
    banReason(user){
        const sanction=this.one('SELECT reason FROM online_sanctions WHERE user_id=? AND (expires IS NULL OR expires>?)',user,this.now());
        if(sanction)return sanction.reason;
        const old=this.one("SELECT body FROM online_legacy WHERE table_name='banned_users' AND json_extract(body,'$.user_id')=? LIMIT 1",user);
        if(!old)return null;
        const reason=JSON.parse(old.body).reason;
        return typeof reason==='string'&&reason.trim()?reason.trim().slice(0,240):'';
    }

    setBan({user,reason,expires=null}){
        if(typeof user!=='string'||!UUID.test(user)||!this.one('SELECT 1 FROM online_users WHERE id=?',user))error('BAD_ACCOUNT');
        if(typeof reason!=='string'||!reason.trim()||Array.from(reason).length>180||/\p{Cc}/u.test(reason))error('BAD_REASON');
        if(expires!==null&&(!Number.isSafeInteger(expires)||expires<=this.now()))error('BAD_EXPIRY');
        this.run('INSERT INTO online_sanctions VALUES(?,?,?,?) ON CONFLICT(user_id) DO UPDATE SET reason=excluded.reason,expires=excluded.expires,updated=excluded.updated',
            user,reason.trim(),expires,this.now());
        this.run('DELETE FROM online_queue WHERE user_id=?',user);
        this.run('DELETE FROM online_presence WHERE user_id=?',user);
        const m=this.member(user);
        if(m){if(m.owner===user)this.close(m.room);else{this.run('DELETE FROM online_members WHERE user_id=?',user);this.changed(m.room);}}
        return {state:'banned',expires};
    }

    constructor(sql,now=()=>Date.now(),uuid=()=>crypto.randomUUID()){
        this.sql=sql;this.now=now;this.uuid=uuid;this.events=[];
        sql.exec('PRAGMA foreign_keys=ON');sql.exec(ONLINE_SCHEMA);sql.exec(DIOS_TUBE_SCHEMA);migrateCharacters(sql);
        activateExistingDonors(this);
    }
    rows(q,...args){return [...this.sql.exec(q,...args)];}
    one(q,...args){return this.rows(q,...args)[0];}
    run(q,...args){this.sql.exec(q,...args);}
    rankedScoring(){return this.one("SELECT value FROM online_meta WHERE key='ranked_scoring'")?.value==='streak'?'streak':'elo';}
    rankedSeason(){return monthlyRanked(this)?rankedMonthAt(this.now()):seasonAt(this.now());}
    name(user){return this.one('SELECT name FROM online_names WHERE user_id=?',user)?.name;}
    member(user){return this.one('SELECT m.*,r.generation,r.owner,r.expires FROM online_members m JOIN online_rooms r ON r.id=m.room WHERE m.user_id=?',user);}
    publicRooms(a){
        if(typeof a.wire!=='string'||!/^bt4-duel-[0-9]+$/.test(a.wire)||
           ![a.content,a.tag_content].every(key=>typeof key==='string'&&/^[a-f0-9]{16}$/.test(key)))error('BAD_PROFILE');
        return {rooms:this.rows(`SELECT r.code,host.name,r.capacity,COUNT(m.user_id) AS occupancy,
                 CASE WHEN r.mode='tag' THEN 2 WHEN r.rules='public-tournament' THEN 1 ELSE 0 END AS kind
            FROM online_rooms r
            JOIN online_members host ON host.room=r.id AND host.peer=1
            JOIN online_members m ON m.room=r.id
            WHERE r.listed=1 AND r.joinable=1 AND r.expires>?
              AND ((r.mode='lobby' AND r.wire=? AND r.content=?) OR
                   (r.mode='tag' AND r.wire='bt4-p2p-2' AND r.content=?))
            GROUP BY r.id HAVING COUNT(m.user_id)<r.capacity
            ORDER BY r.id LIMIT 40`,this.now(),a.wire,a.content,a.tag_content)};
    }
    dragonBallEvent(){
        return this.one("SELECT value FROM online_meta WHERE key='dragon_ball_event'")?.value==='1';
    }
    costumeAccess(user) {
        return this.rows('SELECT costume FROM online_costume_grants WHERE user_id=? ORDER BY costume', user)
            .map(row => row.costume);
    }
    costumeAdministration(query) {
        const search = typeof query === 'string' ? query.normalize('NFKC').trim().toLocaleLowerCase('en-US') : '';
        if (search.length > 36 || /[\x00-\x1f\x7f]/.test(search)) error('BAD_REQUEST');
        const users = search ? this.rows(`SELECT u.id AS user,n.name
            FROM online_users u LEFT JOIN online_names n ON n.user_id=u.id
            WHERE u.id=? OR instr(n.normalized,?)>0
            ORDER BY (u.id=? OR n.normalized=?) DESC,n.normalized,u.id LIMIT 25`,
            search,search,search,search) : [];
        return {costumes:exclusiveCostumes,
            users:users.map(entry=>({...entry,costumes:this.costumeAccess(entry.user)}))};
    }
    setCostumeAccess({user, costume, enabled}) {
        if (typeof user !== 'string' || !/^[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12}$/.test(user) ||
            !exclusiveCostumes.some(entry=>entry.id===costume) ||
            typeof enabled !== 'boolean' || !this.one('SELECT 1 FROM online_users WHERE id=?', user)) {
            throw new Error('BAD_ACCOUNT');
        }
        if (enabled) {
            this.run('INSERT OR IGNORE INTO online_costume_grants VALUES(?,?)', user, costume);
        } else {
            this.run('DELETE FROM online_costume_grants WHERE user_id=? AND costume=?', user, costume);
        }
        return {costume, enabled};
    }
    descriptor(user){
        const m=this.member(user);if(!m||m.expires<=this.now())return {version:1,state:'none'};
        const r=this.one('SELECT * FROM online_rooms WHERE id=?',m.room);
        const ranked=r.wire.startsWith('ranked-v1:');
        const members=this.rows(`SELECT m.peer,m.name,m.role,m.udp,c.name_color,c.background,c.decoration,c.premium_until
            ,p.rating,p.wins,p.losses
            ,(SELECT country FROM online_profile_countries WHERE user_id=m.user_id) country
            ,(SELECT json_group_array(costume) FROM online_costume_grants WHERE user_id=m.user_id) costumes
            ,(SELECT id FROM online_profile_media WHERE user_id=m.user_id AND kind='avatar') avatar
            ,(SELECT id FROM online_profile_media WHERE user_id=m.user_id AND kind='motion') motion
            ,(SELECT id FROM online_profile_media WHERE user_id=m.user_id AND kind='banner') banner
            ,(SELECT id FROM online_profile_banner_motion WHERE user_id=m.user_id) banner_motion
            FROM online_members m LEFT JOIN online_profile_cards c ON c.user_id=m.user_id
             LEFT JOIN ranked_players p ON p.user_id=m.user_id AND p.ruleset='solo' AND m.role='player'
             WHERE m.room=? ORDER BY m.peer`,r.id);
        const now=this.now();
        const matchV2=ranked&&this.one('SELECT 1 FROM ranked_v2_matches WHERE match_id=?',r.generation);
        const picks=ranked&&this.one('SELECT a,b FROM ranked_match_picks WHERE match_id=?',r.generation);
        const round=matchV2?(this.one('SELECT round FROM ranked_v2_rematches WHERE match_id=?',r.generation)?.round??1):0;
        const event=this.dragonBallEvent();
        const rock=event&&r.wire.startsWith('ranked-v1:')&&r.wire.endsWith(RANKED_ROCK_WIRE)&&m.role==='player'
            ?this.one('SELECT seed FROM ranked_rock_rolls WHERE match_id=?',r.generation):null;
        const quick=event&&m.role==='player'&&r.mode==='duel'&&!r.wire.startsWith('ranked-v1:')
            ? this.one('SELECT seed FROM quick_rock_matches WHERE match_id=? AND (a=? OR b=?)',r.generation,user,user) : null;
        return {version:1,room:r.id,code:r.code,generation:r.generation,mode:r.mode,wire:r.wire,content:r.content,
            ...(picks?{ranked_picks:[picks.a,picks.b]}:{}),
            ...(rock?{ranked_rock_seed:rock.seed}:{}),...(round?{ranked_round:round}:{}),
            ...(quick?{quick_rock_seed:quick.seed}:{}),
            rules:r.rules,host:1,self:m.peer,capacity:r.capacity,joinable:!!r.joinable,expires_at:new Date(r.expires).toISOString(),
            members:members.map(member=>{
                const {peer,name,role,avatar,motion,banner,banner_motion,rating,wins,losses}=member;
                const entry={peer,name,role};
                if (role === 'player') {
                    entry.wins = wins ?? 0;
                    entry.losses = losses ?? 0;
                    if (ranked && Number.isInteger(rating)) entry.rating = rating;
                    const costumes = JSON.parse(member.costumes);
                    if (costumes.length) entry.costumes = costumes;
                }
                if(member.name_color==null&&!avatar&&!member.country)return entry;
                const card=profileCard(member,now);
                card.media={...(avatar?{avatar}:{}),...(card.premium&&motion?{motion}:{}),...(card.premium&&banner?{banner}:{}),
                    ...(card.premium&&banner_motion?{banner_motion}:{})};
                return {...entry,card};
            }),
            udp:members.filter(p=>p.udp).map(p=>({peer:p.peer,addresses:JSON.parse(p.udp)}))};
    }
    changed(room){for(const p of this.rows('SELECT user_id FROM online_members WHERE room=?',room))this.events.push({user:p.user_id,event:'bt4.room',body:this.descriptor(p.user_id)});}
    close(room){
        for(const p of this.rows('SELECT m.user_id,r.generation FROM online_members m JOIN online_rooms r ON r.id=m.room WHERE room=?',room))
            this.events.push({user:p.user_id,event:'bt4.closed',body:{room,generation:p.generation}});
        this.run('DELETE FROM online_signals WHERE room=?',room);this.run('DELETE FROM online_members WHERE room=?',room);this.run('DELETE FROM online_rooms WHERE id=?',room);
    }
    prune(){
        advanceRankedMonth(this);
        const now=this.now();for(const r of this.rows('SELECT id FROM online_rooms WHERE expires<=?',now))this.close(r.id);
        pruneDiosTubePreviews(this,now);
        this.run('DELETE FROM ranked_disconnect_claims WHERE last_seen<?',now-300000);
        this.run('DELETE FROM ranked_skill_reports WHERE EXISTS (SELECT 1 FROM ranked_matches m WHERE m.id=match_id AND (m.admitted<? OR m.completed IS NOT NULL OR m.void=1))',now-5400000);
        for(const [table,column] of [['online_queue','expires'],['online_signals','expires'],['online_presence','expires'],['online_sessions','expires']])this.run(`DELETE FROM ${table} WHERE ${column}<=?`,now);
        // Profiles, registered names, match results and rating history are never pruned.
    }
    profile(a){
        if(!['duel','tag','lobby'].includes(a.mode)||typeof a.wire!=='string'||!a.wire.length||a.wire.length>64||
            typeof a.content!=='string'||!a.content.length||a.content.length>128||typeof a.rules!=='string'||!a.rules.length||a.rules.length>128)error('BAD_PROFILE');
    }
    create(user,a){
        this.profile(a);const current=this.member(user);
        if(current){const r=this.descriptor(user);if(current.owner===user&&r.mode===a.mode&&r.wire===a.wire&&r.content===a.content&&r.rules===a.rules)return r;error('ALREADY_IN_ROOM');}
        const name=this.name(user);if(!name)error('NICKNAME_REQUIRED');
        const capacity=a.capacity??(a.mode==='tag'?10:2);if(!Number.isInteger(capacity)||capacity<2||capacity>40||(a.mode==='tag'&&capacity>10))error('BAD_CAPACITY');
        const id=this.uuid(),generation=this.uuid();let code;
        const alphabet='ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
        do {const random=new Uint8Array(6);crypto.getRandomValues(random);code=Array.from(random,x=>alphabet[x%alphabet.length]).join('');}
        while(this.one('SELECT id FROM online_rooms WHERE code=?',code));
        this.run('INSERT INTO online_rooms VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)',id,code,generation,user,a.mode,a.wire,a.content,a.rules,capacity,a.listed===true?1:0,1,this.now()+ROOM_LEASE_MS,2);
        this.run('INSERT INTO online_members(user_id,room,peer,name,role) VALUES(?,?,1,?,?)',user,id,name,'player');
        this.run('DELETE FROM online_queue WHERE user_id=?',user);return this.descriptor(user);
    }
    join(user,a){
        if(typeof a.code!=='string'||!/^[A-HJ-NP-Z2-9]{6}$/.test(a.code.toUpperCase()))error('BAD_CODE');
        const r=this.one('SELECT * FROM online_rooms WHERE code=?',a.code.toUpperCase());if(!r||r.expires<=this.now())error('ROOM_NOT_FOUND');
        if(r.wire!==a.wire||r.content!==a.content)error('INCOMPATIBLE_DATA');
        const existing=this.member(user);if(existing){if(existing.room===r.id)return this.descriptor(user);error('ALREADY_IN_ROOM');}
        const name=this.name(user);if(!name)error('NICKNAME_REQUIRED');const role=a.role??'player';
        if(!['player','spectator'].includes(role)||(r.mode==='tag'&&role!=='player'))error('BAD_PROFILE');
        if(!r.joinable)error('ROOM_BUSY');
        const total=this.one('SELECT count(*) n FROM online_members WHERE room=?',r.id).n;
        const players=this.one("SELECT count(*) n FROM online_members WHERE room=? AND role='player'",r.id).n;
        if(total>=r.capacity||(r.mode==='duel'&&role==='player'&&players>=2))error('ROOM_FULL');
        this.run('INSERT INTO online_members(user_id,room,peer,name,role) VALUES(?,?,?,?,?)',user,r.id,r.next_peer,name,role);
        this.run('UPDATE online_rooms SET next_peer=next_peer+1,expires=? WHERE id=?',this.now()+ROOM_LEASE_MS,r.id);
        this.run('DELETE FROM online_queue WHERE user_id=?',user);this.changed(r.id);return this.descriptor(user);
    }
    queue(user,a,ranked=false,region=''){
        this.profile(a);if(ranked&&(a.ruleset!=='solo'||a.mode!=='duel'||a.rules!=='S'))error('BAD_RULESET');
        if(this.member(user)){const r=this.descriptor(user);if(r.mode===a.mode&&r.wire===(ranked?'ranked-v1:':'')+a.wire&&r.content===a.content&&r.rules===a.rules)return r;error('ALREADY_IN_ROOM');}
        const name=this.name(user);if(!name)error('NICKNAME_REQUIRED');
        let rematch;
        if(ranked&&a.rematch!==undefined){
            if(!rankedV2(this)||typeof a.rematch!=='string'||!UUID.test(a.rematch))error('RANKED_REMATCH_UNAVAILABLE');
            rematch=this.one(`SELECT m.*,coalesce(r.round,1) round
                FROM ranked_matches m JOIN ranked_v2_matches v ON v.match_id=m.id
                LEFT JOIN ranked_v2_rematches r ON r.match_id=m.id WHERE m.id=?`,a.rematch);
            if(!rematch||![rematch.a,rematch.b].includes(user)||rematch.void||rematch.round>=3||
                rematch.season!==this.rankedSeason()||this.one('SELECT match_id FROM ranked_v2_rematches WHERE prior=?',rematch.id))
                error('RANKED_REMATCH_UNAVAILABLE');
            if(!rematch.completed)return {version:1,state:'waiting'};
            if(!rematch.winner||rematch.completed<this.now()-120000||rematch.digest.startsWith('forfeit:'))
                error('RANKED_REMATCH_UNAVAILABLE');
        }
        const event=this.dragonBallEvent();
        const roomWire=ranked&&!event&&a.wire.endsWith(RANKED_ROCK_WIRE)?a.wire.slice(0,-RANKED_ROCK_WIRE.length):a.wire;
        const wire=ranked?'ranked-v1:'+roomWire:roomWire;
        const desired=a.mode==='tag'?({'ffa6-114':6,'2v2-114':4,'5v5-114':10}[a.rules]||0):2;
        if(!desired)error('BAD_PROFILE');
        if(ranked){
            if(!this.one('SELECT 1 FROM online_queue WHERE user_id=? AND expires>?',user,this.now()))queueRankedFighter(this,user,undefined);
            queueRankedFighter(this,user,a.fighter);
        }
        this.run('INSERT INTO online_queue VALUES(?,?,?,?,?,?,?,?) ON CONFLICT(user_id) DO UPDATE SET expires=excluded.expires',user,a.mode,wire,a.content,a.rules,name,this.now()+60000,this.now());
        // Changing queue requires an explicit cancellation; it cannot mutate an existing match.
        if(ranked&&!event)this.run('UPDATE online_queue SET wire=? WHERE user_id=? AND wire=?',wire,user,wire+RANKED_ROCK_WIRE);
        const own=this.one('SELECT * FROM online_queue WHERE user_id=?',user);
        if(own.mode!==a.mode||own.wire!==wire||own.content!==a.content||own.rules!==a.rules)error('ALREADY_QUEUED');
        const quickRocks=event&&!ranked&&a.mode==='duel'&&(a.rules==='S'||a.rules==='T');
        if(quickRocks){
            if(a.rock_version===1)this.run('INSERT OR IGNORE INTO quick_rock_queue VALUES(?)',user);
            else this.run('DELETE FROM quick_rock_queue WHERE user_id=?',user);
        }
        let waiting;
        if(rematch){
            this.run('INSERT OR IGNORE INTO ranked_queue_rematches VALUES(?,?)',user,rematch.id);
            if(this.one('SELECT prior FROM ranked_queue_rematches WHERE user_id=?',user)?.prior!==rematch.id)
                error('ALREADY_QUEUED');
            const opponent=rematch.a===user?rematch.b:rematch.a;
            const peer=this.one(`SELECT q.user_id FROM online_queue q
                JOIN ranked_queue_rematches rq ON rq.user_id=q.user_id AND rq.prior=?
                WHERE q.user_id=? AND q.mode=? AND q.wire=? AND q.content=? AND q.rules=? AND q.expires>?`,
                rematch.id,opponent,a.mode,wire,a.content,a.rules,this.now());
            waiting=peer?[{user_id:rematch.a},{user_id:rematch.b}]:[];
        }else if(ranked&&rankedV2(this)){
            if(this.one('SELECT 1 FROM ranked_queue_rematches WHERE user_id=?',user))error('ALREADY_QUEUED');
            const preference=searchPreference(a.points_filter,a.region_filter,region);
            this.run('INSERT OR IGNORE INTO ranked_queue_preferences VALUES(?,?,?,?)',
                user,preference.points,region,a.region_filter?1:0);
            const now=this.now(),initial=this.rankedScoring()==='streak'?0:1000;
            const players=this.rows(`SELECT q.user_id,q.made,coalesce(p.rating,?) rating,
                     coalesce(p.wins,0) wins,coalesce(p.losses,0) losses,
                     sk.samples skill_samples,sk.counter_rate,sk.combo_avg,
                     coalesce(f.points,'similar') points,coalesce(f.region,'') region,
                     coalesce(f.region_only,0) region_only
                FROM online_queue q
                LEFT JOIN ranked_players p ON p.user_id=q.user_id AND p.ruleset='solo'
                LEFT JOIN ranked_skill sk ON sk.user_id=q.user_id
                LEFT JOIN ranked_queue_preferences f ON f.user_id=q.user_id
                WHERE q.mode=? AND q.wire=? AND q.content=? AND q.rules=? AND q.expires>?
                  AND NOT EXISTS (SELECT 1 FROM ranked_queue_rematches rm WHERE rm.user_id=q.user_id)
                  AND (q.user_id=? OR NOT EXISTS (
                      SELECT 1 FROM ranked_matches m WHERE m.completed>=? AND m.void=0
                        AND ((m.a=? AND m.b=q.user_id) OR (m.b=? AND m.a=q.user_id))
                  ))
                ORDER BY q.made,q.user_id`,initial,a.mode,wire,a.content,a.rules,now,user,now-30000,user,user);
            const me=players.find(row=>row.user_id===user);
            const accepts=(x,y)=>acceptsOpponent({...x,region:x.region_only?x.region:''},y,now);
            let opponent = null, bestDistance = Infinity;
            for (const candidate of players) {
                if (!me || candidate.user_id === user || !accepts(me,candidate) || !accepts(candidate,me)) continue;
                const distance = opponentDistance(me, candidate);
                if (distance < bestDistance) {
                    bestDistance = distance;
                    opponent = candidate;
                }
            }
            waiting=opponent?[me,opponent].sort((a,b)=>a.made-b.made||a.user_id.localeCompare(b.user_id)):[];
        }else if(ranked){
            const now=this.now();
            const streak=this.rankedScoring()==='streak';
            const initial=streak?0:1000;
            const rating=this.one("SELECT rating FROM ranked_players WHERE user_id=? AND ruleset='solo'",user)?.rating??initial;
            const opponent=this.one(`SELECT q.user_id,q.made
                FROM online_queue q
                LEFT JOIN ranked_players p ON p.user_id=q.user_id AND p.ruleset='solo'
                WHERE q.mode=? AND q.wire=? AND q.content=? AND q.rules=? AND q.expires>? AND q.user_id<>?
                  AND abs(coalesce(p.rating,?)-?)<=min(?,100+25*max(0,(?-max(q.made,?))/10000))
                  AND NOT EXISTS (
                      SELECT 1 FROM ranked_matches m WHERE m.completed>=? AND m.void=0
                        AND ((m.a=? AND m.b=q.user_id) OR (m.b=? AND m.a=q.user_id))
                  )
                ORDER BY abs(coalesce(p.rating,?)-?),q.made,q.user_id LIMIT 1`,
                a.mode,wire,a.content,a.rules,now,user,initial,rating,streak?600:400,now,own.made,
                now-30000,user,user,initial,rating);
            waiting=opponent?[{user_id:user},opponent]:[];
            if(opponent&&(opponent.made<own.made||(opponent.made===own.made&&opponent.user_id<user)))waiting.reverse();
        }else{
            waiting=this.rows(`SELECT q.user_id,c.user_id IS NOT NULL AS supports_rocks
                FROM online_queue q LEFT JOIN quick_rock_queue c ON c.user_id=q.user_id
                WHERE q.mode=? AND q.wire=? AND q.content=? AND q.rules=? AND q.expires>?
                ORDER BY q.made,q.user_id LIMIT ?`,a.mode,wire,a.content,a.rules,this.now(),desired);
        }
        if(waiting.length<desired)return {version:1,state:'waiting'};
        const host=waiting[0].user_id;
        const first=this.create(host,{...a,wire,capacity:a.mode==='duel'?40:desired,listed:false});
        for(const peer of waiting.slice(1))this.join(peer.user_id,{code:first.code,wire,content:a.content,role:'player'});
        if(ranked){
            const now=this.now(),season=this.rankedSeason(),b=waiting[1].user_id,streak=this.rankedScoring()==='streak';
            for(const u of [host,b])this.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo',?,?) ON CONFLICT(user_id,ruleset) DO UPDATE SET name=excluded.name",u,this.name(u),streak?0:1000);
            this.run('INSERT INTO ranked_matches(id,season,a,b,admitted,seen_a,seen_b) VALUES(?,?,?,?,?,?,?)',first.generation,season,host,b,now,now,now);
            pairRankedFighters(this,first.generation,host,b);
            admitAbandonment(this,first.generation);
            if(rankedV2(this))this.run('INSERT INTO ranked_v2_matches VALUES(?)',first.generation);
            if(rematch)this.run('INSERT INTO ranked_v2_rematches VALUES(?,?,?)',first.generation,rematch.id,rematch.round+1);
            if(streak)this.run('INSERT INTO ranked_streak_matches VALUES(?)',first.generation);
            if(event&&monthlyRanked(this)&&a.wire.endsWith(RANKED_ROCK_WIRE))rollRankedRock(this,first.generation);
        }else if(quickRocks&&waiting.every(player=>player.supports_rocks))rollQuickRock(this,first.generation,host,waiting[1].user_id);
        this.changed(first.room);return {...this.descriptor(user),...(ranked?{ranked:true,ruleset:'solo'}:{})};
    }
    signal(user,a){
        const m=this.member(user);if(!m||m.generation!==a.generation)error('NOT_A_MEMBER');
        const other=this.one('SELECT user_id FROM online_members WHERE room=? AND peer=? AND user_id<>?',m.room,a.to,user);if(!other)error('BAD_RECIPIENT');
        if(!['duel','tag','voice'].includes(a.channel)||!a.body||typeof a.body!=='object'||Array.isArray(a.body)||bytes(JSON.stringify(a.body))>16000)error('BAD_SIGNAL');
        const b=a.body,keys=Object.keys(b).filter(k=>k!=='revision').sort().join(',');
        if(a.kind==='udp'){
            if(a.channel!=='duel'||keys!=='addresses,nonce'||!Array.isArray(b.addresses)||b.addresses.length<1||b.addresses.length>4||
                b.addresses.some(x=>typeof x!=='string'||x.length>96||!/^[a-fA-F0-9.:\[\]]+$/.test(x))||!/^[a-f0-9]{32,64}$/.test(b.nonce))error('BAD_SIGNAL');
            this.run('UPDATE online_members SET udp=? WHERE user_id=?',JSON.stringify(b.addresses),user);
        }else if(['offer','answer'].includes(a.kind)){
            if(a.channel==='duel'||keys!=='sdp'||typeof b.sdp!=='string'||!b.sdp.length||b.sdp.length>14000)error('BAD_SIGNAL');
        }else if(a.kind==='candidate'){
            if(a.channel==='duel'||keys!=='candidate,mid'||typeof b.candidate!=='string'||!b.candidate.length||b.candidate.length>2048||typeof b.mid!=='string'||b.mid.length>32)error('BAD_SIGNAL');
        }else if(a.kind==='restart'){if(a.channel!=='voice'||Object.keys(b).length)error('BAD_SIGNAL');}
        else error('SIGNAL_KIND_NOT_ALLOWED');
        if(a.channel==='voice'&&a.kind!=='restart'&&(!Number.isInteger(b.revision)||b.revision<1||b.revision>2147483647))error('BAD_SIGNAL');
        const body={version:1,room:m.room,generation:m.generation,from:m.peer,to:a.to,channel:a.channel,kind:a.kind,body:b};
        if(this.one('SELECT count(*) n FROM online_signals WHERE recipient=? AND expires>?',other.user_id,this.now()).n>=256)error('RATE_LIMITED');
        this.run('INSERT INTO online_signals(room,generation,recipient,body,expires) VALUES(?,?,?,?,?)',m.room,m.generation,other.user_id,JSON.stringify(body),this.now()+60000);
        this.events.push({user:other.user_id,event:'bt4.signal',body});return {version:1,state:'sent'};
    }
    recordRankedSkill(match, user, skill) {
        const maximum = [1000, 128, 100];
        if (!Array.isArray(skill) || skill.length !== 2 || !skill.every(side =>
            Array.isArray(side) && side.length === maximum.length &&
            side.every((n, i) => Number.isInteger(n) && n >= 0 && n <= maximum[i]))) return;

        this.run('INSERT OR IGNORE INTO ranked_skill_reports VALUES(?,?,?)', match.id, user, JSON.stringify(skill));
    }

    settleRankedSkill(match) {
        const rows = this.rows('SELECT stats FROM ranked_skill_reports WHERE match_id=?', match.id);
        this.run('DELETE FROM ranked_skill_reports WHERE match_id=?', match.id);
        if (rows.length !== 2 || rows[0].stats !== rows[1].stats) return;

        const sides = JSON.parse(rows[0].stats);
        for (const [side, user] of [match.a, match.b].entries()) {
            const [hits, counters, combo] = sides[side];
            const otherHits = sides[1 - side][0];
            if (hits + otherHits < 8) continue;
            const rate = Math.min(1, counters / Math.max(12, otherHits));
            this.run(`INSERT INTO ranked_skill VALUES(?,1,?,?) ON CONFLICT(user_id) DO UPDATE SET
                counter_rate=ranked_skill.counter_rate+(excluded.counter_rate-ranked_skill.counter_rate)/min(samples+1,24),
                combo_avg=ranked_skill.combo_avg+(excluded.combo_avg-ranked_skill.combo_avg)/min(samples+1,24),
                samples=min(samples+1,24)`, user, rate, combo);
        }
    }

    streakDelta(user,rating,winner,opponentRating){
        if(!winner)return 0;
        const current=this.one('SELECT wins,points FROM ranked_streaks WHERE user_id=?',user)||{wins:0,points:0};
        const won=user===winner;
        const delta=won?Math.min(100000-rating,13+2*current.wins):-Math.min(rating,Math.max(1,Math.round(32/(1+10**((opponentRating-rating)/400)))));
        this.run('INSERT INTO ranked_streaks VALUES(?,?,?) ON CONFLICT(user_id) DO UPDATE SET wins=excluded.wins,points=excluded.points',
            user,won?current.wins+1:0,won?current.points+delta:0);
        return delta;
    }
    rankedV2Delta(m,winner,a,b,abandonment){
        if(!winner)return [0,0];
        const loser=winner===m.a?m.b:m.a, idx=winner===m.a?0:1, ratings=[a,b];
        const streak=(this.one('SELECT wins FROM ranked_streaks WHERE user_id=?',winner)?.wins??0)+1;
        const above=this.one("SELECT count(*) n FROM ranked_players WHERE ruleset='solo' AND (rating>? OR (rating=? AND user_id<?))",ratings[idx],ratings[idx],winner).n;
        const score=scoreRankedWinner(ratings[idx],ratings[1-idx],streak,above<10);
        this.run('INSERT INTO ranked_streaks VALUES(?,?,?) ON CONFLICT(user_id) DO UPDATE SET wins=excluded.wins,points=ranked_streaks.points+excluded.points',winner,streak,score.bonus);
        this.run('INSERT INTO ranked_streaks VALUES(?,0,0) ON CONFLICT(user_id) DO UPDATE SET wins=0,points=0',loser);
        const deltas=[0,0];
        deltas[idx]=score.gain;
        deltas[1-idx]=-Math.min(ratings[1-idx],abandonment?.penalty??score.loss);
        if(abandonment)this.run('UPDATE ranked_abandonments SET penalty_applied=?,reward_applied=? WHERE match_id=?',-deltas[1-idx],score.gain,m.id);
        return deltas;
    }
    settlement(m,winner,digest){
        if(m.completed)return;
        const a=this.one("SELECT rating FROM ranked_players WHERE user_id=? AND ruleset='solo'",m.a).rating;
        const b=this.one("SELECT rating FROM ranked_players WHERE user_id=? AND ruleset='solo'",m.b).rating;
        const streak=!!this.one('SELECT 1 FROM ranked_streak_matches WHERE match_id=?',m.id);
        const abandonment=confirmedAbandonment(this,m,winner,digest);
        const elo=!!this.one('SELECT 1 FROM ranked_match_picks WHERE match_id=?',m.id);
        const v2=!elo&&!!this.one('SELECT 1 FROM ranked_v2_matches WHERE match_id=?',m.id);
        let deltas=[0,0];
        if(v2)deltas=this.rankedV2Delta(m,winner,a,b,abandonment);
        else if(abandonment){
            const wi=winner===m.a?0:1,li=1-wi,ratings=[a,b];
            deltas[wi]=streak&&!elo?this.streakDelta(winner,ratings[wi],winner,ratings[li]):eloForfeitReward(ratings[wi],ratings[li]);
            deltas[li]=-Math.min(ratings[li],abandonment.penalty);
            // A confirmed departure resets the quitter's streak.
            this.run('INSERT INTO ranked_streaks VALUES(?,0,0) ON CONFLICT(user_id) DO UPDATE SET wins=0,points=0',abandonment.quitter);
            this.run('UPDATE ranked_abandonments SET penalty_applied=?,reward_applied=? WHERE match_id=?',-deltas[li],deltas[wi],m.id);
        }else if(streak&&!elo)deltas=[this.streakDelta(m.a,a,winner,b),this.streakDelta(m.b,b,winner,a)];
        if(!v2&&(!streak||elo)&&!abandonment){
            const score=winner===m.a?1:winner===m.b?0:.5;
            const gain=Math.max(-a,b-100000,Math.min(b,100000-a,Math.round(32*(score-1/(1+10**((b-a)/400))))));
            deltas=[gain,-gain];
        }
        for(const [u,before,delta] of [[m.a,a,deltas[0]],[m.b,b,deltas[1]]]){
            const win=winner===u?1:0,loss=winner&&winner!==u?1:0;
            this.run("UPDATE ranked_players SET rating=rating+?,wins=wins+?,losses=losses+? WHERE user_id=? AND ruleset='solo'",delta,win,loss,u);
            this.run('INSERT INTO ranked_history VALUES(?,?,?,?,?)',m.id,u,before,before+delta,delta);
            this.run('INSERT INTO ranked_weekly VALUES(?,?,?,?) ON CONFLICT(season,user_id) DO UPDATE SET wins=wins+excluded.wins,losses=losses+excluded.losses',m.season,u,win,loss);
        }
        this.run('DELETE FROM ranked_disconnect_claims WHERE match_id=?',m.id);
        this.run('UPDATE ranked_matches SET completed=?,winner=?,digest=? WHERE id=?',this.now(),winner,digest,m.id);
        settleRankedMastery(this,m,winner);
        mirrorRanked(this,this.one('SELECT * FROM ranked_matches WHERE id=?',m.id));
    }
    ranked(user,op,a,region){
        if(a.ruleset&&a.ruleset!=='solo')error('BAD_RULESET');
        advanceRankedMonth(this);const season=this.rankedSeason(),monthly=monthlyRanked(this);
        const paused=this.one("SELECT value FROM online_meta WHERE key='ranked_paused'")?.value==='1';
        if(paused&&op==='queue')error('RANKED_NOT_ENABLED');
        // Legacy clients infer surrender from pause ownership. They must update
        // before a new match can use the fixed abandonment penalty.
        if(op==='queue'&&abandonmentEnabled(this)&&a.abandonment_version!==2)error('UPDATE_REQUIRED');
        if(op==='queue'){
            if(rankedV2(this)&&a.ranked_version!==2)error('UPDATE_REQUIRED');
            return this.queue(user,a,true,region);
        }
        if(op==='status'){
            const scoring=this.rankedScoring();
            const v2=rankedV2(this);
            const streak=v2||scoring==='streak'?this.one('SELECT wins,points FROM ranked_streaks WHERE user_id=?',user):null;
            return {version:1,enabled:!paused,season,mastery:true,scoring:v2?'ranked_v2':scoring,filter_timeout_seconds:v2?FILTER_TIMEOUT_MS/1000:0,normal_loss_policy:'opponent_rating_v1',forfeit_penalty:abandonmentEnabled(this)?ABANDONMENT_PENALTY:0,forfeit_grace_seconds:ABANDONMENT_GRACE_MS/1000,weekly_reset:false,monthly_reset:monthly,reset_period:monthly?'monthly':null,ranked_rocks:monthly&&this.dragonBallEvent(),next_reset_at:monthly?new Date(rankedMonthEnd(this.now())).toISOString():null,
                fighter_mastery:rankedOwnMastery(this,season,user),
                ...(this.dragonBallEvent()?rankedCollection(this,user):{dragon_balls:0,collection_position:0}),streak_wins:streak?.wins??0,streak_points:streak?.points??0,
                ...(this.one("SELECT rating,wins,losses FROM ranked_players WHERE user_id=? AND ruleset='solo'",user)||{rating:scoring==='streak'?0:1000,wins:0,losses:0})};
        }
        if(op==='top'){
            if(Object.hasOwn(a,'fighter'))return rankedMasteryTop(this,season,a.fighter);
            let top=this.one('SELECT * FROM ranked_top WHERE season=?',season);
            if(!top||top.updated<=this.now()-600000){
                const rows=this.rows(`SELECT p.name,p.rating,w.wins,w.losses,
                    ((SELECT count(*) FROM ranked_rock_finds f WHERE f.user_id=p.user_id AND f.ball>0)+
                     (SELECT count(*) FROM quick_rock_finds f WHERE f.user_id=p.user_id AND f.ball>0)) dragon_balls
                    FROM ranked_weekly w JOIN ranked_players p ON p.user_id=w.user_id AND p.ruleset='solo'
                    WHERE w.season=? ORDER BY p.rating DESC,w.wins DESC,w.losses ASC,p.user_id LIMIT 100`,season);
                top={updated:this.now(),entries:JSON.stringify(rows)};this.run('INSERT INTO ranked_top VALUES(?,?,?) ON CONFLICT(season) DO UPDATE SET updated=excluded.updated,entries=excluded.entries',season,top.updated,top.entries);
            }const entries=JSON.parse(top.entries);
            if(!this.dragonBallEvent())for(const row of entries)row.dragon_balls=0;
            return {season,updated_at:new Date(top.updated).toISOString(),entries};
        }
        if(typeof a.match!=='string'||!UUID.test(a.match))error('BAD_REQUEST');
        const m=this.one('SELECT * FROM ranked_matches WHERE id=?',a.match);if(!m||![m.a,m.b].includes(user))error('NOT_A_PARTICIPANT');
        if(op==='rock')return this.dragonBallEvent()?claimRankedRock(this,m,user,a.event):{state:'unavailable'};
        if(op==='performance'){
            if(!this.one('SELECT 1 FROM ranked_v2_matches WHERE match_id=?',m.id))error('BAD_REQUEST');
            if(m.void)return {state:m.digest==='performance'?'cancelled':'expired'};
            if(m.completed)return {state:'completed'};
            const now=this.now();
            if(this.one('SELECT 1 FROM ranked_reports WHERE match_id=?',m.id))return {state:'completed'};
            const began=Math.max(m.started_a??now,m.started_b??now);
            if(now-began<23000)return {state:'waiting'};
            if(now-began>45000)return {state:'expired'};
            this.run('INSERT OR IGNORE INTO ranked_v2_performance VALUES(?,?,?)',m.id,user,now);
            const both=this.one('SELECT count(*) n FROM ranked_v2_performance WHERE match_id=?',m.id).n===2;
            if(!both)return {state:'waiting'};
            this.run("UPDATE ranked_matches SET void=1,digest='performance' WHERE id=? AND completed IS NULL",m.id);
            this.run('DELETE FROM ranked_disconnect_claims WHERE match_id=?',m.id);
            return {state:'cancelled'};
        }
        const result=state=>({state,...(this.one('SELECT after_rating rating,delta FROM ranked_history WHERE match_id=? AND user_id=?',m.id,user)||{}),
            under_review:!!this.one('SELECT 1 FROM ranked_reviews WHERE match_id=?',m.id)});
        const selection=characterSelection(a);
        if(selection&&(selection.a.length!==1||selection.b.length!==1))error('BAD_CHARACTERS');
        if(m.completed){saveRankedCharacters(this,m,a);if(selection)mirrorRanked(this,m);return result('already_applied');}
        const now=this.now(),epoch=Number(this.one("SELECT value FROM online_meta WHERE key='ranked_epoch_ms'")?.value||0);
        if(m.void||m.admitted<now-5400000||(monthly&&(m.season!==season||m.admitted<epoch))){
            saveRankedCharacters(this,m,a);if(selection)mirrorRanked(this,m);return result('expired');
        }
        if(op==='report'){
            saveRankedCharacters(this,m,a);if(selection)mirrorRanked(this,m);
            if(!Number.isInteger(a.outcome)||a.outcome<0||a.outcome>2||typeof a.digest!=='string'||!/^[a-f0-9]{64}$/.test(a.digest))error('BAD_RESULT');
            const old=this.one('SELECT * FROM ranked_reports WHERE match_id=? AND user_id=?',m.id,user);
            if(old&&(old.digest!==a.digest||old.outcome!==a.outcome))error('RESULT_CONFLICT');
            voteRankedFighters(this,m,user,selection);
            this.run('INSERT OR IGNORE INTO ranked_reports VALUES(?,?,?,?)',m.id,user,a.outcome,a.digest);
            this.recordRankedSkill(m,user,a.skill);
            const other=this.one('SELECT * FROM ranked_reports WHERE match_id=? AND user_id<>?',m.id,user);if(!other)return result('waiting');
            if(other.digest!==a.digest||other.outcome!==a.outcome)return result('disputed');
            this.settlement(m,a.outcome===0?m.a:a.outcome===1?m.b:null,a.digest);
            this.settleRankedSkill(m);
            return result('applied');
        }
        if(!['heartbeat','forfeit'].includes(op))error('BAD_REQUEST');
        const side=user===m.a?'a':'b',firstStart=m['started_'+side]==null,previousSeen=m['seen_'+side];
        if(op==='heartbeat'){
            this.run(`UPDATE ranked_matches SET seen_${side}=?,started_${side}=coalesce(started_${side},?) WHERE id=?`,now,now,m.id);
            m['seen_'+side]=now;m['started_'+side]=m['started_'+side]??now;
        }
        saveRankedCharacters(this,m,a);
        if(selection&&firstStart)mirrorRanked(this,m);
        if(m.started_a==null||m.started_b==null)return result('waiting');
        const policy=this.one('SELECT 1 FROM ranked_abandonments WHERE match_id=?',m.id);
        const proof=policy?abandonmentProof(this,m,user,op,a,previousSeen,now):null;
        let quitter=null;
        if(policy)quitter=proof?.quitter??null;
        else if(op==='forfeit'&&a.reason==='local_quit')quitter=user;
        else if(op==='heartbeat'&&a.peer_gone===true){
            const other=side==='a'?'b':'a';if(m['seen_'+other]<now-45000)quitter=other==='a'?m.a:m.b;
        }
        if(!quitter)return result('waiting');
        const winner=quitter===m.a?m.b:m.a;
        const conflicting=this.rows('SELECT outcome FROM ranked_reports WHERE match_id=?',m.id).some(r=>r.outcome!==(winner===m.a?0:1));
        if(conflicting&&!(op==='forfeit'&&a.reason==='local_quit'))return result('waiting');
        if(proof)confirmAbandonment(this,m,proof,now);
        this.settlement(m,winner,'forfeit:'+quitter);return result('applied');
    }
    command(user,op,a={},region=''){
        this.events=[];
        if(!UUID.test(user)||!this.one('SELECT id FROM online_users WHERE id=?',user))error('AUTH_REQUIRED');
        const limit=op==='dios_tube_preview_save'?diosTubePreviewLimit+128:op==='dios_tube_submit'?diosTubeRecordLimit:op!=='profile_media_save'?18000
            : a?.animation!==undefined?profileAnimationRequestLimit
            : a?.kind==='avatar'&&typeof a?.detail==='string'?148000:18000;
        if(!a||typeof a!=='object'||Array.isArray(a)||bytes(JSON.stringify(a))>limit)error('BAD_REQUEST');
        if(['dios_tube_list','dios_tube_like','dios_tube_view','dios_tube_submit','dios_tube_fetch','dios_tube_preview_get','dios_tube_preview_save'].includes(op))return diosTubeCommand(this,user,op,a);
        if(op==='profile_card_get')return ownProfileCard(this,user);
        if(op==='profile_media_get')return getProfileMedia(this,user,a);
        if(op==='profile_card_save'||op==='profile_media_save'){
            const card=op==='profile_card_save'?ownProfileCard(this,user,a.card ?? null):saveProfileMedia(this,user,a);
            const member=this.member(user);
            if(member)this.changed(member.room);
            return card;
        }
        if(op==='nickname_get')return this.name(user)?{state:'ready',name:this.name(user)}:{state:'required'};
        if(op==='nickname_set'){
            if(typeof a.name!=='string')error('INVALID_NICKNAME');const name=a.name.normalize('NFKC').trim();
            if(!name.length||bytes(name)>19||/\p{Cc}/u.test(name)||name.toLocaleLowerCase('en-US')==='player')error('INVALID_NICKNAME');
            const normalized=name.toLocaleLowerCase('en-US'),existing=this.one('SELECT user_id FROM online_names WHERE normalized=?',normalized);
            if(existing&&existing.user_id!==user)error('NICKNAME_TAKEN');
            this.run('INSERT INTO online_names VALUES(?,?,?) ON CONFLICT(user_id) DO UPDATE SET name=excluded.name,normalized=excluded.normalized',user,name,normalized);
            this.run('UPDATE ranked_players SET name=? WHERE user_id=?',name,user);return {state:'ready',name};
        }
        if(op==='match_report')return reportOnlineMatch(this,user,a);
        if(op==='quick_rock'){
            if(typeof a.match!=='string'||!UUID.test(a.match))error('BAD_REQUEST');
            return this.dragonBallEvent()?claimQuickRock(this,user,a):{state:'unavailable'};
        }
        if(op.startsWith('ranked_'))return this.ranked(user,op.slice(7),a,region);
        if(op==='create')return this.create(user,a);
        if(op==='join')return this.join(user,a);
        if(op==='queue')return this.queue(user,a);
        if(op==='costume_access')return {costumes:this.costumeAccess(user)};
        if(op==='get')return this.descriptor(user);
        if(op==='signal')return this.signal(user,a);
        if(op==='cancel'){this.run('DELETE FROM online_queue WHERE user_id=?',user);return {state:'cancelled'};}
        if(op==='leave'){
            const m=this.member(user);if(!m||a.generation&&a.generation!==m.generation)return {state:'left'};
            if(user===m.owner)this.close(m.room);else{this.run('DELETE FROM online_members WHERE user_id=?',user);this.changed(m.room);}return {state:'left'};
        }
        if(op==='lease'){
            const m=this.member(user);if(!m)error('NOT_A_MEMBER');
            if(typeof a.joinable==='boolean'&&m.owner!==user)error('NOT_OWNER');
            this.run('UPDATE online_rooms SET expires=? WHERE id=?',this.now()+ROOM_LEASE_MS,m.room);
            if(typeof a.joinable==='boolean')this.run('UPDATE online_rooms SET joinable=? WHERE id=?',a.joinable?1:0,m.room);return this.descriptor(user);
        }
        if(op==='get_signals'){
            const m=this.member(user);if(!m||m.generation!==a.generation)error('NOT_A_MEMBER');
            const after=Number.isSafeInteger(a.after)&&a.after>=0?a.after:0;
            const packets=this.rows('SELECT id,body FROM online_signals WHERE recipient=? AND generation=? AND id>? AND expires>? ORDER BY id LIMIT 64',user,m.generation,after,this.now());
            let size=0,cursor=after;const signals=[];
            for(const packet of packets){const n=bytes(packet.body);if(signals.length&&size+n>14500)break;size+=n;signals.push(JSON.parse(packet.body));cursor=packet.id;}
            return {cursor,signals};
        }
        if(op==='presence'){
            if(a.active)this.run('INSERT INTO online_presence VALUES(?,?) ON CONFLICT(user_id) DO UPDATE SET expires=excluded.expires',user,this.now()+360000);
            else this.run('DELETE FROM online_presence WHERE user_id=?',user);
            return {online:this.one('SELECT count(*) n FROM online_presence WHERE expires>?',this.now()).n};
        }
        if(op==='counts')return Object.fromEntries(this.rows('SELECT rules,count(*) n FROM online_queue WHERE wire=? AND content=? AND expires>? GROUP BY rules',a.wire,a.content,this.now()).map(r=>[({'ffa6-114':'F6','2v2-114':'T2','5v5-114':'T5'}[r.rules]||r.rules),r.n]));
        if(op==='voice'){
            if(typeof a.token!=='string'||!/^[a-f0-9]{64}$/.test(a.token)||![0,1].includes(a.seat))error('BAD_REQUEST');
            const r=this.one("SELECT id,code,owner FROM online_rooms WHERE mode='duel' AND wire='bt4-voice-direct-1' AND content=? AND expires>?",a.token,this.now());
            if(!r){if(a.seat===1)return {state:'waiting'};return this.create(user,{mode:'duel',wire:'bt4-voice-direct-1',content:a.token,rules:'voice-direct',capacity:2});}
            if(this.member(user)?.room===r.id)return this.descriptor(user);
            if(a.seat===0||r.owner===user)error('NOT_OWNER');return this.join(user,{code:r.code,wire:'bt4-voice-direct-1',content:a.token});
        }
        if(op==='public_rooms')return this.publicRooms(a);
        if(op==='list')return {rooms:this.rows('SELECT code,mode,rules,capacity FROM online_rooms WHERE mode=? AND wire=? AND content=? AND listed=1 AND joinable=1 AND expires>? ORDER BY id LIMIT 40',a.mode,a.wire,a.content,this.now())};
        error('BAD_REQUEST');
    }
}
