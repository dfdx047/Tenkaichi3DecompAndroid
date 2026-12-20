import test from 'node:test';
import assert from 'node:assert/strict';
import {DatabaseSync} from 'node:sqlite';
import {OnlineCore} from '../online_core.mjs';
const profile={mode:'duel',wire:'hotfix',content:'abcd',rules:'S',ruleset:'solo',abandonment_version:2};
function fixture(){
 const db=new DatabaseSync(':memory:');let now=Date.parse('2026-11-19T15:00:00Z');
 const sql={exec(q,...a){if(!a.length&&!/^(SELECT|PRAGMA table_info)/i.test(q)){db.exec(q);return [];}return db.prepare(q).all(...a);}};
 const c=new OnlineCore(sql,()=>now);
 c.run("INSERT INTO online_meta VALUES('ranked_scoring','streak')");c.run("INSERT INTO online_meta VALUES('ranked_abandonment_v2','1')");
 function user(name,rating=1000){const u=crypto.randomUUID();c.run('INSERT INTO online_users VALUES(?,?)',u,now);c.command(u,'nickname_set',{name});c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo',?,?)",u,name,rating);return u;}
 function call(u,op,args={}){db.exec('BEGIN');try{let r=c.command(u,op,args);db.exec('COMMIT');return r;}catch(e){db.exec('ROLLBACK');throw e;}}
 function pair(a,b){
  let match;
  // Keep both tickets alive while the rating range widens.
  for(let elapsed=0;elapsed<=210000&&!match;elapsed+=5000){
   for(const u of [a,b]){
    const queued=call(u,'ranked_queue',profile);
    if(queued.generation){match=c.one('SELECT * FROM ranked_matches WHERE id=?',queued.generation);break;}
   }
   if(!match)now+=5000;
  }
  assert.ok(match,'both players should match once their rating ranges overlap');
  for(const u of [a,b])call(u,'ranked_heartbeat',{match:match.id});
  return match;
 }
 function finish(m,winner){const outcome=winner===m.a?0:winner===m.b?1:2,digest='e'.repeat(64);for(const u of [m.a,m.b])call(u,'ranked_report',{match:m.id,outcome,digest});}
 return {c,user,call,pair,finish,tick:n=>now+=n};
}
test('normal losses never tax accumulated streak gains, in either seat and across rating gaps',()=>{
 for(const reverse of [false,true])for(const streak of [0,3,20,10000])for(const difference of [-500,0,500]){
  const f=fixture(),loser=f.user('Loser',1000),winner=f.user('Winner',1000+difference);
  f.c.run('INSERT INTO ranked_streaks VALUES(?,?,?)',loser,streak,streak?640:0);
  const m=reverse?f.pair(loser,winner):f.pair(winner,loser);f.finish(m,winner);
  const h=f.c.one('SELECT * FROM ranked_history WHERE match_id=? AND user_id=?',m.id,loser);
  assert.equal(h.delta,difference===0?-16:difference===500?-2:-30);
  assert.equal(f.call(loser,'ranked_status').streak_wins,0);
  assert.equal(f.call(winner,'ranked_heartbeat',{match:m.id}).delta,13);
  for(let i=0;i<3;i++)f.call(loser,'ranked_heartbeat',{match:m.id});
  assert.equal(f.call(loser,'ranked_status').rating,h.after_rating);
 }
});
test('six agreed normal wins against the same opponent are scored, not automatically held',()=>{
 const f=fixture(),a=f.user('Winner'),b=f.user('Opponent');
 for(let i=0;i<6;i++){
  const m=f.pair(a,b);f.finish(m,a);
  const result=f.call(a,'ranked_heartbeat',{match:m.id});
  assert.equal(result.delta,13+2*i);assert.equal(result.under_review,false);
  f.call(m.a,'leave',{generation:m.id});f.tick(60000);
 }
 assert.equal(f.c.one('SELECT count(*) n FROM ranked_reviews').n,0);
});
test('requeue waits instead of instantly rematching, then creates a new independently scored generation',()=>{
 const f=fixture(),a=f.user('Alpha'),b=f.user('Beta');
 const old=f.pair(a,b);f.finish(old,a);f.call(old.a,'leave',{generation:old.id});
 assert.equal(f.call(a,'ranked_queue',profile).state,'waiting');
 assert.equal(f.call(b,'ranked_queue',profile).state,'waiting');
 f.tick(30001);const next=f.call(a,'ranked_queue',profile);
 assert.ok(next.generation&&next.generation!==old.id);
 const m=f.c.one('SELECT * FROM ranked_matches WHERE id=?',next.generation);
 for(const u of [a,b])f.call(u,'ranked_heartbeat',{match:m.id});
 f.finish(m,b);assert.equal(f.call(b,'ranked_heartbeat',{match:m.id}).delta,13);
 assert.equal(f.c.one('SELECT count(*) n FROM ranked_history').n,4);
});
test('a third queued opponent can play while a just-finished pairing is cooling down',()=>{
 const f=fixture(),a=f.user('Alpha'),b=f.user('Beta'),c=f.user('Gamma');
 const old=f.pair(a,b);f.finish(old,a);f.call(old.a,'leave',{generation:old.id});
 f.call(a,'ranked_queue',profile);f.call(b,'ranked_queue',profile);
 f.call(c,'ranked_queue',profile);
 assert.equal(f.c.one('SELECT count(*) n FROM ranked_matches').n,2);
 const m=f.c.one('SELECT * FROM ranked_matches WHERE id<>?',old.id);
 assert.ok([m.a,m.b].includes(c));
});
test('confirmed Ranked results credit the base fighter once and a defeat deducts mastery',()=>{
 const f=fixture(),a=f.user('Alpha'),b=f.user('Beta'),m=f.pair(a,b);
 const result={match:m.id,outcome:m.a===a?0:1,digest:'f'.repeat(64),char_a:59,char_b:122};
 f.call(m.a,'ranked_report',result);
 assert.equal(f.call(a,'ranked_top',{fighter:3}).entries.length,0);
 f.call(m.b,'ranked_report',result);
 assert.equal(f.call(m.b,'ranked_report',result).state,'already_applied');
 const top=f.call(a,'ranked_top',{fighter:122});
 assert.equal(top.base,3);
 assert.deepEqual(top.entries.map(({name,rating,wins,losses})=>[name,rating,wins,losses]),[
  ['Alpha',1016,1,0],['Beta',984,0,1]
 ]);
 const alpha=f.call(a,'ranked_status',{}).fighter_mastery;
 const beta=f.call(b,'ranked_status',{}).fighter_mastery;
 assert.deepEqual([alpha[3],alpha[59],alpha[122]],[1016,1016,1016]);
 assert.deepEqual([beta[3],beta[59],beta[122]],[984,984,984]);
 assert.equal(alpha[102],undefined);
 assert.deepEqual(f.call(f.user('Charlie'),'ranked_status',{}).fighter_mastery,{});
});
test('disputed fighter selections leave mastery untouched while the global match still settles',()=>{
 const f=fixture(),a=f.user('Alpha'),b=f.user('Beta'),m=f.pair(a,b);
 const result={match:m.id,outcome:0,digest:'a'.repeat(64),char_a:59,char_b:122};
 f.call(m.a,'ranked_report',result);
 assert.equal(f.call(m.b,'ranked_report',{...result,char_a:0}).state,'applied');
 assert.equal(f.call(a,'ranked_top',{fighter:3}).entries.length,0);
});
test('both clients receive the same queued fighters and that match uses Elo',()=>{
 const f=fixture(),a=f.user('Alpha'),b=f.user('Beta');
 f.call(a,'ranked_queue',{...profile,fighter:59});
 const room=f.call(b,'ranked_queue',{...profile,fighter:102});
 assert.ok(room.generation);
 const m=f.c.one('SELECT * FROM ranked_matches WHERE id=?',room.generation);
 const expected=m.a===a?[59,102]:[102,59];
 assert.deepEqual(room.ranked_picks,expected);
 assert.deepEqual(f.call(a,'ranked_queue',{...profile,fighter:59}).ranked_picks,expected);
 for(const u of [a,b])f.call(u,'ranked_heartbeat',{match:m.id});
 f.finish(m,a);
 assert.equal(f.call(a,'ranked_heartbeat',{match:m.id}).delta,16);
 assert.equal(f.call(b,'ranked_heartbeat',{match:m.id}).delta,-16);
});
