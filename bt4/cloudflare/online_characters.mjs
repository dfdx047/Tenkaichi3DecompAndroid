// Numeric engine roster IDs, matching Tt_ChooseSeat in port/src/tag_team.c.
// Optional metadata: it is deliberately excluded from every result digest.
export const ROSTER_ID_LIMIT=512;
export function characterSelection(args){
    const keys=['char_a','char_b','chars_a','chars_b'];
    if(!keys.some(k=>Object.hasOwn(args,k)))return null;
    const scalar=Object.hasOwn(args,'char_a')||Object.hasOwn(args,'char_b');
    const array=Object.hasOwn(args,'chars_a')||Object.hasOwn(args,'chars_b');
    if(scalar&&array)throw new Error('BAD_CHARACTERS');
    const a=scalar?[args.char_a]:args.chars_a,b=scalar?[args.char_b]:args.chars_b;
    if(!Array.isArray(a)||!Array.isArray(b)||!a.length||a.length>10||b.length>7||a.length+b.length>14||
        (!b.length&&args.free_for_all!==true)||[...a,...b].some(id=>!Number.isInteger(id)||id<0||id>=ROSTER_ID_LIMIT))throw new Error('BAD_CHARACTERS');
    return {a,b};
}

export function migrateCharacters(sql){
    if(![...sql.exec('PRAGMA table_info(ranked_matches)')].some(c=>c.name==='chars'))
        sql.exec('ALTER TABLE ranked_matches ADD COLUMN chars TEXT');
    sql.exec(`CREATE TABLE IF NOT EXISTS ranked_character_votes(
        match_id TEXT NOT NULL, user_id TEXT NOT NULL, selection TEXT NOT NULL,
        PRIMARY KEY(match_id,user_id))`);
    sql.exec(`CREATE TABLE IF NOT EXISTS ranked_mastery(
        season TEXT NOT NULL, user_id TEXT NOT NULL, fighter INTEGER NOT NULL,
        rating INTEGER NOT NULL, wins INTEGER NOT NULL, losses INTEGER NOT NULL,
        PRIMARY KEY(season,user_id,fighter))`);
    sql.exec('CREATE INDEX IF NOT EXISTS ranked_mastery_top ON ranked_mastery(season,fighter,rating DESC)');
    sql.exec('CREATE TABLE IF NOT EXISTS ranked_queue_picks(user_id TEXT PRIMARY KEY,fighter INTEGER NOT NULL)');
    sql.exec('CREATE TABLE IF NOT EXISTS ranked_match_picks(match_id TEXT PRIMARY KEY,a INTEGER NOT NULL,b INTEGER NOT NULL)');
}

// Base IDs come from the BT4 character selector's linked-form groups.
const forms = [
    [0,221],[1,2],[3,4,5,6,59,122],[7,8,9,10],[14,15,16],[17,18,19,20,21,205],
    [22,202],[23,203,204],[24,201],[29,30],[31,32,33,35,36,68,113],[34,99],
    [38,217,218,219],[39,40],[41,42,43],[44,45],[46,47],[48,49,50],[51,52,158],
    [53,85,139],[56,165],[57,134],[58,191],[64,220],[66,67],[70,91,92,93,94,95],
    [72,149,225,226],[73,74,173],[75,172],[77,169],[80,170],[81,150],[82,83],
    [98,110],[104,154],[105,106,224],[114,115,116],[118,119,135],[121,171],
    [123,124],[126,127],[129,130],[131,132,133],[136,166],[137,138],[140,141,142,143],
    [147,197],[152,153],[155,216],[159,160],[167,168],[182,183],[188,189,190],
    [198,199,200],[210,211],[227,228]
];
const baseFighter = new Map(forms.flatMap(group => group.map(id => [id, group[0]])));
const masteryFighter = id => Number.isInteger(id) && id >= 0 && id < 250 && (id < 161 || id > 164);

export function queueRankedFighter(core,user,fighter){
    if(fighter===undefined){core.run('DELETE FROM ranked_queue_picks WHERE user_id=?',user);return;}
    if(!masteryFighter(fighter))throw new Error('BAD_CHARACTERS');
    core.run('INSERT OR IGNORE INTO ranked_queue_picks VALUES(?,?)',user,fighter);
    if(core.one('SELECT fighter FROM ranked_queue_picks WHERE user_id=?',user)?.fighter!==fighter)
        throw new Error('ALREADY_QUEUED');
}
export function pairRankedFighters(core,match,a,b){
    const picks=[a,b].map(user=>core.one('SELECT fighter FROM ranked_queue_picks WHERE user_id=?',user)?.fighter);
    core.run('DELETE FROM ranked_queue_picks WHERE user_id IN (?,?)',a,b);
    if(picks.every(masteryFighter))core.run('INSERT INTO ranked_match_picks VALUES(?,?,?)',match,...picks);
}

export function voteRankedFighters(core,m,user,selection){
    if(!selection || !masteryFighter(selection.a[0]) || !masteryFighter(selection.b[0]))return;
    core.run('INSERT OR IGNORE INTO ranked_character_votes VALUES(?,?,?)',m.id,user,JSON.stringify(selection));
}

export function settleRankedMastery(core,m,winner){
    const votes=core.rows('SELECT selection FROM ranked_character_votes WHERE match_id=?',m.id);
    core.run('DELETE FROM ranked_character_votes WHERE match_id=?',m.id);
    if(!winner||votes.length!==2||votes[0].selection!==votes[1].selection)return;
    const {a,b}=JSON.parse(votes[0].selection);
    const fighters=[baseFighter.get(a[0])??a[0],baseFighter.get(b[0])??b[0]];
    const users=[m.a,m.b];
    const ratings=users.map((user,i)=>core.one('SELECT rating FROM ranked_mastery WHERE season=? AND user_id=? AND fighter=?',m.season,user,fighters[i])?.rating??1000);
    for(let i=0;i<2;i++){
        const won=winner===users[i],expected=1/(1+10**((ratings[1-i]-ratings[i])/400));
        const rating=Math.max(0,Math.min(100000,ratings[i]+Math.round(32*((won?1:0)-expected))));
        core.run(`INSERT INTO ranked_mastery VALUES(?,?,?,?,?,?) ON CONFLICT(season,user_id,fighter)
            DO UPDATE SET rating=excluded.rating,wins=wins+excluded.wins,losses=losses+excluded.losses`,
            m.season,users[i],fighters[i],rating,won?1:0,won?0:1);
    }
}

export function rankedMasteryTop(core,season,fighter){
    if(!masteryFighter(fighter))throw new Error('BAD_CHARACTERS');
    const base=baseFighter.get(fighter)??fighter;
    const entries=core.rows(`SELECT p.name,m.rating,m.wins,m.losses FROM ranked_mastery m
        JOIN ranked_players p ON p.user_id=m.user_id AND p.ruleset='solo'
        WHERE m.season=? AND m.fighter=? ORDER BY m.rating DESC,m.wins DESC,m.losses,m.user_id LIMIT 100`,season,base);
    return {season,fighter,base,updated_at:new Date(core.now()).toISOString(),entries};
}

export function rankedOwnMastery(core,season,user){
    const rows=core.rows(
        'SELECT fighter,rating FROM ranked_mastery WHERE season=? AND user_id=? ORDER BY fighter',season,user);
    const ratings=new Map(rows.map(row=>[row.fighter,row.rating]));
    const result=Object.fromEntries(ratings);
    for(const [fighter,base] of baseFighter)
        if(ratings.has(base))result[fighter]=ratings.get(base);
    return result;
}

export function mirrorRanked(core,m){
    const chars=m.chars?JSON.parse(m.chars):null;
    // Live Cloudflare rows have their own provenance. Imported bodies retain
    // every existing field when their corresponding match receives metadata.
    const rows=[];
    for(const source of ['primary','secondary','cloudflare'])for(const key of [m.id,JSON.stringify([m.id,null,null,null,null])]){
        const row=core.one("SELECT source,row_key,body FROM online_legacy WHERE source=? AND table_name='ranked_matches' AND row_key=?",source,key);
        if(row)rows.push(row);
    }
    if(!rows.some(r=>r.source==='cloudflare'))rows.push({source:'cloudflare',row_key:m.id,body:'{}'});
    for(const row of rows){
        const body={...JSON.parse(row.body),id:m.id,player_a:m.a,player_b:m.b,started_a:m.started_a,
            started_b:m.started_b,completed:m.completed,winner:m.winner,result_digest:m.digest,chars};
        core.run('INSERT INTO online_legacy VALUES(?,?,?,?) ON CONFLICT(source,table_name,row_key) DO UPDATE SET body=excluded.body',row.source,'ranked_matches',row.row_key,JSON.stringify(body));
    }
}

export function saveRankedCharacters(core,m,args){
    const chars=characterSelection(args);if(!chars)return;
    if(chars.a.length!==1||chars.b.length!==1)throw new Error('BAD_CHARACTERS');
    // Never let a late or contradictory reporter replace a recorded selection.
    // Metadata disagreement must not prevent settlement of an existing result.
    if(!m.chars&&(m.started_a!=null||m.started_b!=null)){
        m.chars=JSON.stringify(chars);core.run('UPDATE ranked_matches SET chars=? WHERE id=?',m.chars,m.id);
    }
}

export function reportOnlineMatch(core,user,args){
    const chars=characterSelection(args);
    if(!chars||typeof args.match!=='string'||args.match.length>160||typeof args.generation!=='string'||
        !args.match.startsWith(args.generation+':')||!['duel','tag'].includes(args.mode))throw new Error('BAD_CHARACTERS');
    const key=args.match,old=core.one("SELECT body FROM online_legacy WHERE source='cloudflare' AND table_name='online_matches' AND row_key=?",key);
    let body=old?JSON.parse(old.body):null;
    if(!body){
        const room=core.member(user);
        if(!room||room.generation!==args.generation)throw new Error('NOT_A_MEMBER');
        const r=core.one('SELECT mode,owner FROM online_rooms WHERE id=?',room.room);
        if((args.mode==='tag')!==(r.mode==='tag'))throw new Error('BAD_CHARACTERS');
        if(args.mode==='tag'&&(chars.a.length+chars.b.length>10||(!args.free_for_all&&(chars.a.length>5||chars.b.length>5))))throw new Error('BAD_CHARACTERS');
        const members=core.rows('SELECT user_id,peer,name,role FROM online_members WHERE room=?',room.room);
        const resolve=(side)=>{
            const ids=args['peers_'+side],names=args['names_'+side],list=chars[side];
            if(args.mode==='tag'){
                if(!Array.isArray(ids)||ids.length!==list.length)throw new Error('BAD_CHARACTERS');
                return ids.map(id=>{if(id===0)return null;const p=members.find(p=>p.peer===id&&p.role==='player');if(!Number.isSafeInteger(id)||!p)throw new Error('BAD_CHARACTERS');return p.user_id;});
            }
            if(!Array.isArray(names)||names.length!==1)throw new Error('BAD_CHARACTERS');
            const p=members.find(p=>p.name===names[0]&&p.role==='player');if(!p)throw new Error('BAD_CHARACTERS');
            return list.map(()=>p.user_id);
        };
        const players_a=resolve('a'),players_b=resolve('b');
        if(![...players_a,...players_b].includes(user)&&r.owner!==user)throw new Error('NOT_A_PARTICIPANT');
        body={id:key,generation:args.generation,mode:args.mode,free_for_all:args.free_for_all===true,chars,
            players_a,players_b,started_a:core.now(),started_b:core.now(),character_reports:[],result_reports:{}};
    }
    if(![...body.players_a,...body.players_b].includes(user))throw new Error('NOT_A_PARTICIPANT');
    if(JSON.stringify(chars)!==JSON.stringify(body.chars))return {state:'characters_disputed'};
    if(!body.character_reports.includes(user))body.character_reports.push(user);
    if(Object.hasOwn(args,'outcome')){
        if(!Number.isInteger(args.outcome)||args.outcome<0||args.outcome>2||typeof args.digest!=='string'||!/^[a-f0-9]{64}$/.test(args.digest))throw new Error('BAD_RESULT');
        if(!body.result_reports[user])body.result_reports[user]={outcome:args.outcome,digest:args.digest};
        const humans=[...new Set([...body.players_a,...body.players_b].filter(Boolean))];
        if(humans.every(u=>body.result_reports[u]?.outcome===args.outcome&&body.result_reports[u]?.digest===args.digest)){
            body.completed??=core.now();body.outcome=args.outcome;body.result_digest=args.digest;
        }
    }
    core.run("INSERT INTO online_legacy VALUES('cloudflare','online_matches',?,?) ON CONFLICT(source,table_name,row_key) DO UPDATE SET body=excluded.body",key,JSON.stringify(body));
    return {state:'recorded'};
}
