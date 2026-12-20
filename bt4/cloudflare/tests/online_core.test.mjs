import test from 'node:test';
import './online_characters.test.mjs';
import assert from 'node:assert/strict';
import {DatabaseSync} from 'node:sqlite';
import {OnlineCore,seasonAt,clientAtLeast} from '../online_core.mjs';
import {activateExistingDonors,fulfillProfilePass,grantProfilePass,officialDonorLifetime,revokeProfilePass} from '../online_profile_cards.mjs';
const month = 30 * 24 * 60 * 60 * 1000;
import {applyProfileWebhook,profileCheckout,verifyProfileWebhook} from '../online_profile_checkout.mjs';
import {kofiCheckout,kofiEnabled} from '../online_profile_kofi.mjs';
import {createHmac} from 'node:crypto';
import {OnlineCoordinator} from '../online_worker.mjs';

function fixture(){
    const db=new DatabaseSync(':memory:');let now=Date.parse('2026-11-11T15:00:00Z');
    const sql={exec(q,...args){if(!args.length&&!/^(SELECT|PRAGMA table_info)/i.test(q)){db.exec(q);return [];}return db.prepare(q).all(...args);}};
    const c=new OnlineCore(sql,()=>now);const ids=[];
    function user(name){const id=crypto.randomUUID();c.run('INSERT INTO online_users VALUES(?,?)',id,now);if(name)c.command(id,'nickname_set',{name});ids.push(id);return id;}
    const invoke=(u,op,a={})=>{db.exec('BEGIN');try{const r=c.command(u,op,a);db.exec('COMMIT');return r;}catch(e){db.exec('ROLLBACK');throw e;}};
    return {c,db,user,invoke,tick:n=>now+=n,ids};
}
const profile={mode:'duel',wire:'test-v1',content:'abcd',rules:'S'};
test('Dios Tube exposes the active top ten and deduplicates reactions',()=>{
    const f=fixture(),a=f.user('DiosAlpha'),b=f.user('DiosBravo');
    for(let i=0;i<11;++i){
        const now=f.c.now(),id='replay-'+i;
        f.c.run('INSERT INTO ranked_matches(id,season,a,b,admitted,seen_a,seen_b,completed,winner) VALUES(?,?,?,?,?,?,?,?,?)',
            id,'test',a,b,now-10000,now,now,now,a);
        f.c.run('INSERT INTO dios_tube_replays VALUES(?,?)',id,i);
    }
    const catalog=f.invoke(a,'dios_tube_list').replays;
    assert.deepEqual(catalog.map(x=>x.id),Array.from({length:10},(_,i)=>'replay-'+(10-i)));
    assert.equal(Object.hasOwn(catalog[0],'score'),false);
    const id=catalog[0].id;
    f.invoke(a,'dios_tube_like',{id,liked:true});
    f.invoke(a,'dios_tube_like',{id,liked:true});
    f.invoke(a,'dios_tube_view',{id});
    f.invoke(a,'dios_tube_view',{id});
    assert.deepEqual({...f.invoke(b,'dios_tube_view',{id})},{likes:1,views:2,liked:0});
    assert.equal(f.invoke(a,'dios_tube_like',{id,liked:false}).likes,0);
    assert.throws(()=>f.invoke(a,'dios_tube_view',{id:'replay-0'}),/REPLAY_UNAVAILABLE/);
    f.tick(86400001);
    assert.deepEqual(f.invoke(a,'dios_tube_list').replays,[]);
});
test('Dios Tube stores a replay only after the two ranked fighters submit matching inputs',()=>{
    const f=fixture(),a=f.user('ReplayLeft'),b=f.user('ReplayRight'),c=f.user('ReplayOther');
    const now=f.c.now(),id='agreed-replay';
    f.c.run('INSERT INTO ranked_matches(id,season,a,b,admitted,seen_a,seen_b,completed,winner) VALUES(?,?,?,?,?,?,?,?,?)',
        id,'test',a,b,now-10000,now,now,now,a);
    const record={id,build:'0.1.39.6-R3.4',stage:4,fighters:[[86,0],[31,1]],frames:32,tracks:[30,32],time:4,
        random:Buffer.alloc(627*4).toString('base64'),inputs:Buffer.alloc(32*12).toString('base64'),
        stats:{hits:32,zCounters:5,longestCombo:9}};
    assert.throws(()=>f.invoke(a,'dios_tube_submit',{...record,tracks:[29,32]}),/BAD_REPLAY_RECORD/);
    assert.throws(()=>f.invoke(c,'dios_tube_submit',record),/REPLAY_UNAVAILABLE/);
    assert.equal(f.invoke(a,'dios_tube_submit',{...record,ping:42}).state,'waiting');
    assert.throws(()=>f.invoke(c,'dios_tube_fetch',{id}),/REPLAY_UNAVAILABLE/);
    assert.equal(f.invoke(b,'dios_tube_submit',{...record,ping:78,stats:{...record.stats,hits:36}}).state,'ready');
    assert.equal(f.invoke(c,'dios_tube_list',{build:'0.1.39.6-R3.2'}).replays.length,0);
    assert.throws(()=>f.invoke(c,'dios_tube_fetch',{id,build:'0.1.39.6-R3.2'}),/REPLAY_UNAVAILABLE/);
    const first=f.invoke(c,'dios_tube_list').replays[0];
    assert.equal(first.id,id);
    assert.deepEqual([first.player_a,first.player_b],['ReplayLeft','ReplayRight']);
    assert.equal(Object.hasOwn(first,'a'),false);
    assert.equal(Object.hasOwn(first,'b'),false);
    const {stats,...publicRecord}=record;
    assert.deepEqual(f.invoke(c,'dios_tube_fetch',{id}),{...publicRecord,pings:[42,78]});
});
test('card customizations follow the account and expose cosmetics without payment data',()=>{
    const f=fixture(),a=f.user('Alpha'),b=f.user('Bravo');
    assert.throws(()=>f.invoke(a,'profile_card_save',{card:{premium_until:99999}}),/BAD_PROFILE_CARD/);
    assert.throws(()=>f.invoke(a,'profile_card_save',{card:{background:8}}),/BAD_PROFILE_CARD/);
    assert.throws(()=>f.invoke(a,'profile_card_save',{card:{decoration:1}}),/PROFILE_PASS_REQUIRED/);
    f.invoke(a,'profile_card_save',{card:{name_color:4,background:2}});
    const room=f.invoke(a,'create',profile);
    const guest=f.invoke(b,'join',{...profile,code:room.code});
    assert.deepEqual(guest.members[0].card,{name_color:4,background:2,decoration:0,premium:false,media:{}});
    assert.equal(guest.members[1].card,undefined);
    f.invoke(a,'profile_card_save',{card:{background:3}});
    assert.equal(f.c.events.find(event=>event.user===b).body.members[0].card.background,3);
});
test('RGB name and banner colors can be saved while older clients receive presets',()=>{
    const f=fixture(), player=f.user('ColorTest'), observer=f.user('ColorPeer');
    const rgb=0x075ab3;
    assert.throws(()=>f.invoke(player,'profile_card_save',{card:{name_rgb:0x1000000}}),/BAD_PROFILE_CARD/);
    const card=f.invoke(player,'profile_card_save',{card:{name_rgb:rgb,banner_rgb:0x263c4a}});
    assert.equal(card.name_rgb,rgb);
    assert.equal(card.name_color,0);
    assert.equal(card.banner_rgb,0x263c4a);
    assert.equal(card.background,0);
    const room=f.invoke(player,'create',profile);
    const peer=f.invoke(observer,'join',{...profile,code:room.code});
    assert.equal(peer.members.find(m=>m.name==='ColorTest').card.name_rgb,rgb);
    assert.equal(peer.members.find(m=>m.name==='ColorTest').card.banner_rgb,0x263c4a);
    assert.equal(f.invoke(player,'profile_card_save',{card:{background:3}}).banner_rgb,undefined);
});

test('a complimentary pass enables premium without creating a payment',()=>{
    const f=fixture(), user=f.user('CompPass'), expires=f.c.now()+2*month;
    assert.equal(grantProfilePass(f.c,{user_id:user,until_ms:expires}).premium_until,expires);
    assert.equal(f.c.one('SELECT COUNT(*) n FROM online_profile_payments').n,0);
    assert.equal(f.invoke(user,'profile_card_save',{card:{decoration:2}}).decoration,2);
    const paid={user_id:user,payment_id:'paid_comp_pass',amount_minor:300,currency:'usd',paid_at:f.c.now()};
    assert.equal(fulfillProfilePass(f.c,paid).premium_until,officialDonorLifetime);
    revokeProfilePass(f.c,paid.payment_id);
    assert.equal(f.invoke(user,'profile_card_get').premium_until,expires);
    f.tick(2*month);
    assert.equal(f.invoke(user,'profile_card_get').premium,false);
});

test('a verified three-dollar receipt grants lifetime access and retries are idempotent',()=>{
    const f=fixture(),a=f.user('Alpha'),b=f.user('Bravo');
    const paidAt=f.c.now();
    const receipt={user_id:a,payment_id:'payment_123',amount_minor:300,currency:'usd',paid_at:paidAt};
    assert.throws(()=>fulfillProfilePass(f.c,{...receipt,amount_minor:99}),/BAD_PROFILE_PAYMENT/);
    assert.equal(fulfillProfilePass(f.c,receipt).premium_until,officialDonorLifetime);
    assert.equal(fulfillProfilePass(f.c,receipt).premium_until,officialDonorLifetime);
    assert.throws(()=>fulfillProfilePass(f.c,{...receipt,user_id:b}),/BAD_PROFILE_PAYMENT/);
    f.invoke(a,'profile_card_save',{card:{name_color:5,background:2,decoration:1}});
    f.tick(12*month);
    assert.equal(f.invoke(a,'profile_card_get').decoration,1);
    assert.deepEqual(f.invoke(a,'profile_card_get'),{
        name_color:5,background:2,decoration:1,premium:true,media:{},premium_until:officialDonorLifetime
    });
    assert.equal(f.invoke(b,'profile_card_get').premium,false);
    assert.equal(fulfillProfilePass(f.c,{...receipt,payment_id:'payment_456',paid_at:f.c.now()}).decoration,1);
});
test('existing verified receipts activate lifetime access and refunded receipts stay inactive',()=>{
    const f=fixture(), paid=f.user('Paid'), refunded=f.user('Refunded');
    f.c.run('INSERT INTO online_profile_payments VALUES(?,?,?)','legacy_paid',paid,f.c.now());
    f.c.run('INSERT INTO online_profile_payments VALUES(?,?,?)','legacy_refund',refunded,f.c.now());
    revokeProfilePass(f.c,'legacy_refund');
    f.tick(2*month);
    activateExistingDonors(f.c);
    activateExistingDonors(f.c);
    assert.equal(f.invoke(paid,'profile_card_get').premium_until,officialDonorLifetime);
    assert.equal(f.invoke(refunded,'profile_card_get').premium,false);
});
test('high-resolution animation preserves 120 timings and room access with legacy playback',()=>{
    const f=fixture(), owner=f.user('Animated'), guest=f.user('Guest'), outsider=f.user('Outsider');
    const width=192,height=192;
    // A JPEG SOF0 header with the dimensions of the full atlas.
    const atlas=Buffer.alloc(84000,0x80);
    Buffer.from([0xff,0xd8,0xff,0xc0,0,8,8,11,64,6,0,3]).copy(atlas);
    const animation={width,height,atlas:atlas.toString('base64'),delays:Array(120).fill(40)};
    const options={kind:'motion',frames:Array(6).fill(Buffer.alloc(2048).toString('base64')),delays:Array(6).fill(800),animation};
    assert.throws(()=>f.invoke(owner,'profile_media_save',options),/PROFILE_PASS_REQUIRED/);
    grantProfilePass(f.c,{user_id:owner,until_ms:f.c.now()+month});
    assert.throws(()=>f.invoke(owner,'profile_media_save',{...options,animation:{...animation,width:160}}),/BAD_PROFILE_MEDIA/);
    const id=f.invoke(owner,'profile_media_save',options).media.motion;
    const room=f.invoke(owner,'create',profile);
    f.invoke(guest,'join',{...profile,code:room.code});
    assert.deepEqual(f.invoke(guest,'profile_media_get',{id,animation:true}).animation,animation);
    const legacy=f.invoke(guest,'profile_media_get',{id,detail:true});
    assert.equal(legacy.animation,undefined);
    assert.equal(legacy.frames.length,6);
    assert.throws(()=>f.invoke(outsider,'profile_media_get',{id,animation:true}),/PROFILE_MEDIA_UNAVAILABLE/);
});

test('profile media is fetched on demand, scoped to a room, and follows pass expiration',()=>{
    const f=fixture(),a=f.user('Alpha'),b=f.user('Bravo'),outside=f.user('Charlie');
    const avatar=Buffer.alloc(2048,19).toString('base64');
    const banner=Buffer.alloc(8192,7).toString('base64');
    const motion={kind:'motion',frames:Array(6).fill(avatar),delays:Array(6).fill(125)};
    assert.throws(()=>f.invoke(a,'profile_media_save',motion),/PROFILE_PASS_REQUIRED/);
    assert.throws(()=>f.invoke(a,'profile_media_save',{kind:'avatar',frames:[avatar+'='],delays:[100]}),/BAD_PROFILE_MEDIA/);
    const common=f.invoke(a,'profile_media_save',{kind:'avatar',frames:[avatar],delays:[100]}).media.avatar;
    assert.throws(()=>f.invoke(b,'profile_media_get',{id:common}),/PROFILE_MEDIA_UNAVAILABLE/);
    const room=f.invoke(a,'create',profile);
    const guest=f.invoke(b,'join',{...profile,code:room.code});
    assert.deepEqual(guest.members[0].card.media,{avatar:common});
    assert.equal(f.invoke(b,'profile_media_get',{id:common}).frames[0],avatar);
    grantProfilePass(f.c,{user_id:a,until_ms:f.c.now()+month});
    const animated=f.invoke(a,'profile_media_save',motion).media.motion;
    const cover=f.invoke(a,'profile_media_save',{kind:'banner',frames:[banner],delays:[100]}).media.banner;
    const animatedCover=f.invoke(a,'profile_media_save',{...motion,kind:'banner_motion'}).media.banner_motion;
    assert.equal(f.invoke(b,'profile_media_get',{id:animated}).frames.length,6);
    assert.equal(f.invoke(b,'profile_media_get',{id:cover}).frames[0],banner);
    assert.equal(f.invoke(b,'profile_media_get',{id:animatedCover}).kind,'banner_motion');
    assert.throws(()=>f.invoke(outside,'profile_media_get',{id:animated}),/PROFILE_MEDIA_UNAVAILABLE/);
    f.tick(month);
    assert.deepEqual(f.invoke(a,'profile_card_get').media,{avatar:common});
    assert.throws(()=>f.invoke(a,'profile_media_get',{id:cover}),/PROFILE_MEDIA_UNAVAILABLE/);
    assert.throws(()=>f.invoke(a,'profile_media_get',{id:animatedCover}),/PROFILE_MEDIA_UNAVAILABLE/);
    assert.deepEqual(f.invoke(a,'profile_media_save',{kind:'avatar',remove:true}).media,{});
});
test('large profile photos retain detail for new clients and keep legacy clients compatible',()=>{
    const f=fixture(), user=f.user('HiRes');
    const photo=Buffer.from(Uint8Array.from({length:12800},(_,i)=>i%251)).toString('base64');
    const id=f.invoke(user,'profile_media_save',{kind:'avatar',frames:[photo],delays:[100]}).media.avatar;
    assert.equal(f.invoke(user,'profile_media_get',{id,hd:true}).frames[0],photo);
    const legacy=Buffer.from(f.invoke(user,'profile_media_get',{id}).frames[0],'base64');
    assert.equal(legacy.length,2048);
    assert.equal(legacy[0],162);
    assert.equal(legacy[1],163);
});

test('optional full-color avatar detail stays inside the wire limit and is negotiated separately',()=>{
    const f=fixture(), user=f.user('FullColor');
    const frames=[Buffer.alloc(2048).toString('base64')];
    const original='iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=';
    const oversized=Buffer.from(original,'base64');
    oversized.writeUInt32BE(769,16);oversized.writeUInt32BE(769,20);
    const avatar={kind:'avatar',frames,delays:[100]};
    assert.throws(()=>f.invoke(user,'profile_media_save',{...avatar,detail:oversized.toString('base64')}),/BAD_PROFILE_MEDIA/);
    const id=f.invoke(user,'profile_media_save',{...avatar,detail:original}).media.avatar;
    assert.equal(f.invoke(user,'profile_media_get',{id,detail:true}).detail,original);
    assert.equal(f.invoke(user,'profile_media_get',{id,hd:true}).detail,undefined);
    assert.deepEqual(f.invoke(user,'profile_media_get',{id}).frames,frames);
    oversized.writeUInt32BE(768,16);oversized.writeUInt32BE(768,20);
    const hdDetail=Buffer.concat([oversized,Buffer.alloc(95000-oversized.length)]).toString('base64');
    const hdUser=f.user('FullColorHD');
    const hdId=f.invoke(hdUser,'profile_media_save',{...avatar,detail:hdDetail}).media.avatar;
    assert.equal(f.invoke(hdUser,'profile_media_get',{id:hdId,detail:true}).detail,undefined);
    assert.equal(f.invoke(hdUser,'profile_media_get',{id:hdId,detail:2}).detail,hdDetail);
    assert.throws(()=>f.invoke(hdUser,'profile_media_save',{
        ...avatar,detail:Buffer.concat([oversized,Buffer.alloc(96001-oversized.length)]).toString('base64')
    }),/BAD_PROFILE_MEDIA/);
});

test('the shared avatar slot switches between GIF and static images and removal clears both',()=>{
    const f=fixture(),user=f.user('Avatar');
    const frame=Buffer.alloc(2048,23).toString('base64');
    const gif={kind:'motion',frames:[frame],delays:[125]};
    assert.throws(()=>f.invoke(user,'profile_media_save',gif),/PROFILE_PASS_REQUIRED/);
    fulfillProfilePass(f.c,{user_id:user,payment_id:'avatar_receipt',amount_minor:300,currency:'usd',paid_at:f.c.now()});
    const gifId=f.invoke(user,'profile_media_save',gif).media.motion;
    const photo=f.invoke(user,'profile_media_save',{...gif,kind:'avatar'}).media;
    assert.ok(photo.avatar);
    assert.equal(photo.motion,undefined);
    assert.throws(()=>f.invoke(user,'profile_media_get',{id:gifId}),/PROFILE_MEDIA_UNAVAILABLE/);
    f.invoke(user,'profile_media_save',gif);
    assert.deepEqual(f.invoke(user,'profile_media_save',{kind:'avatar',remove:true}).media,{});
});
test('checkout uses the authenticated account and the webhook requires signed paid USD 3 events',async()=>{
    const f=fixture(),a=f.user('Alpha');
    const env={STRIPE_PROFILE_SECRET_KEY:'sk_test_example',STRIPE_PROFILE_WEBHOOK_SECRET:'whsec_example',
        STRIPE_PROFILE_RETURN_URL:'https://example.com/profile'};
    const link=await profileCheckout(env,a,async (url,{body})=>{
        assert.equal(url,'https://api.stripe.com/v1/checkout/sessions');
        assert.equal(body.get('client_reference_id'),a);
        assert.equal(body.get('line_items[0][price_data][unit_amount]'),'300');
        assert.equal(body.get('mode'),'payment');
        return Response.json({url:'https://checkout.stripe.com/c/pay/test'});
    });
    assert.equal(link.url,'https://checkout.stripe.com/c/pay/test');
    const ts=Math.floor(f.c.now()/1000);
    const payment={object:'checkout.session',livemode:false,mode:'payment',client_reference_id:a,
        metadata:{product:'bt4_profile_30_days'},payment_status:'paid',amount_total:300,currency:'usd',payment_intent:'pi_example'};
    const original={type:'checkout.session.completed',livemode:false,created:ts,data:{object:payment}};
    const raw=JSON.stringify(original);
    const header='t='+ts+',v1='+createHmac('sha256',env.STRIPE_PROFILE_WEBHOOK_SECRET).update(ts+'.'+raw).digest('hex');
    await assert.rejects(verifyProfileWebhook(env.STRIPE_PROFILE_WEBHOOK_SECRET,header,raw+' ',f.c.now()),/BAD_PROFILE_SIGNATURE/);
    await assert.rejects(verifyProfileWebhook(env.STRIPE_PROFILE_WEBHOOK_SECRET,header,raw,f.c.now()+301000),/BAD_PROFILE_SIGNATURE/);
    const verified=await verifyProfileWebhook(env.STRIPE_PROFILE_WEBHOOK_SECRET,header,raw,f.c.now());
    const event=(edit)=>({...original,data:{object:{...payment,...edit}}});
    assert.equal(applyProfileWebhook(f.c,env,event({payment_status:'unpaid'})),false);
    assert.equal(applyProfileWebhook(f.c,env,event({amount_total:95})),false);
    assert.equal(f.invoke(a,'profile_card_get').premium,false);
    assert.equal(applyProfileWebhook(f.c,env,verified),true);
    assert.equal(applyProfileWebhook(f.c,env,verified),true);
    assert.equal(f.invoke(a,'profile_card_get').premium_until,officialDonorLifetime);
    assert.equal(applyProfileWebhook(f.c,env,{...event({refunded:true}),type:'charge.refunded'}),true);
    assert.equal(f.invoke(a,'profile_card_get').premium,false);
    assert.equal(applyProfileWebhook(f.c,env,verified),true);
    assert.equal(f.invoke(a,'profile_card_get').premium,false);
});
test('the coordinator webhook uses the raw signed request and records payment without a player session',async()=>{
    const f=fixture(),user=f.user('Alpha');
    f.tick(Date.now()-f.c.now());
    const env={STRIPE_PROFILE_SECRET_KEY:'sk_test_example',STRIPE_PROFILE_WEBHOOK_SECRET:'whsec_example'};
    const coordinator=Object.assign(Object.create(OnlineCoordinator.prototype),{
        env,core:f.c,ctx:{storage:{transactionSync:fn=>fn()}}
    });
    const ts=Math.floor(f.c.now()/1000),raw=JSON.stringify({
        type:'checkout.session.completed',livemode:false,created:ts,data:{object:{
            object:'checkout.session',livemode:false,mode:'payment',client_reference_id:user,
            metadata:{product:'bt4_profile_30_days'},payment_status:'paid',amount_total:300,currency:'usd',payment_intent:'pi_webhook'
        }}
    });
    const signature='t='+ts+',v1='+createHmac('sha256',env.STRIPE_PROFILE_WEBHOOK_SECRET).update(ts+'.'+raw).digest('hex');
    const request=body=>new Request('https://example.com/v5/profile/payment-webhook',{
        method:'POST',body,headers:{'Stripe-Signature':signature}
    });
    assert.equal((await coordinator.fetch(request(raw+' '))).status,400);
    assert.equal(f.invoke(user,'profile_card_get').premium,false);
    assert.equal((await coordinator.fetch(request(raw))).status,200);
    assert.equal(f.invoke(user,'profile_card_get').premium,true);
});
test('Ko-fi purchase activates only the linked profile and each order is usable once', async()=>{
    const f=fixture(),a=f.user('Alpha'),b=f.user('Bravo');
    const env={KOFI_PROFILE_ORIGIN:'https://sandbox.example.com',KOFI_PROFILE_TOKEN:'fake-token-only-for-tests'};
    assert.equal(kofiEnabled({...env,KOFI_PROFILE_ORIGIN:'https://sandbox.example.com/redirect'}),false);
    const coordinator=Object.create(OnlineCoordinator.prototype);
    coordinator.core=f.c;coordinator.env=env;
    coordinator.ctx={storage:{transactionSync:fn=>fn()}};
    const order=kofiCheckout(f.c,env,a),code=order.url.split('/').pop();
    assert.deepEqual(kofiCheckout(f.c,env,a),order);
    const page=await coordinator.fetch(new Request(order.url,{headers:{'Accept-Language':'es'}}));
    assert.equal(page.status,200);
    assert.equal(page.headers.get('referrer-policy'),'no-referrer');
    const html=await page.text();
    assert.match(html,/https:\/\/ko-fi\.com\/nautaro/);
    assert.ok(html.includes(code));
    assert.ok(html.includes('donación única de 3 USD'));
    assert.ok(html.includes('Donador oficial de BT4'));
    const event={verification_token:env.KOFI_PROFILE_TOKEN,type:'Donation',is_subscription_payment:false,
        kofi_transaction_id:'2b4e4eb0-002d-4f84-8af1-8c69198a1da2',timestamp:new Date(f.c.now()).toISOString(),
        amount:'3.00',currency:'USD',message:code};
    const send=changes=>coordinator.fetch(new Request('https://sandbox.example.com/v5/profile/kofi/webhook',{
        method:'POST',body:new URLSearchParams({data:JSON.stringify({...event,...changes})})
    }));
    assert.equal((await send({verification_token:'wrong'})).status,401);
    for(const changes of [{message:'ordinary tip'},{amount:'1.00'},{amount:'3.01'},{currency:'EUR'},{type:'Shop Order'},
        {is_subscription_payment:true},{timestamp:new Date(f.c.now()-10000).toISOString()}]){
        assert.equal((await send(changes)).status,200);
        assert.equal(f.invoke(a,'profile_card_get').premium,false);
    }
    assert.equal((await send({})).status,200);
    assert.equal(f.invoke(a,'profile_card_get').premium_until,officialDonorLifetime);
    assert.equal(f.invoke(b,'profile_card_get').premium,false);
    assert.equal((await coordinator.fetch(new Request(order.url))).status,404);
    f.tick(5000);
    assert.equal((await send({})).status,200);
    assert.equal((await send({kofi_transaction_id:'second-charge',timestamp:new Date(f.c.now()).toISOString()})).status,200);
    assert.equal(f.invoke(a,'profile_card_get').premium_until,officialDonorLifetime);
    const second=kofiCheckout(f.c,env,b);
    f.tick(86400001);
    assert.equal((await send({kofi_transaction_id:'expired-charge',message:second.url.split('/').pop(),
        timestamp:new Date(f.c.now()).toISOString()})).status,200);
    assert.equal(f.invoke(b,'profile_card_get').premium,false);
});

test('private rooms work in both hosting directions and isolate outsiders',()=>{
    const f=fixture(),a=f.user('Alpha'),b=f.user('Bravo'),outside=f.user('Charlie');
    for(const [host,guest] of [[a,b],[b,a]]){
        const r=f.invoke(host,'create',profile),j=f.invoke(guest,'join',{...profile,code:r.code});
        assert.equal(j.members.length,2);assert.notEqual(j.self,r.self);
        assert.throws(()=>f.invoke(outside,'signal',{generation:r.generation,to:j.self,channel:'tag',kind:'offer',body:{sdp:'test'}}),/NOT_A_MEMBER/);
        f.invoke(host,'signal',{generation:r.generation,to:j.self,channel:'duel',kind:'udp',body:{addresses:['127.0.0.1:1234'],nonce:'a'.repeat(32)}});
        assert.equal(f.invoke(guest,'get').udp.length,1);
        f.invoke(host,'leave',{generation:r.generation});
    }
});
test('the public directory lists compatible vacant rooms and hides private or expired rooms',()=>{
    const f=fixture(),reader=f.user('Browser');
    const query={wire:'bt4-duel-1429484564',content:'aabbccdd11223344',tag_content:'9988776655443311'};
    const duel={mode:'lobby',wire:query.wire,content:query.content,rules:'S',capacity:3};
    const tag={mode:'tag',wire:'bt4-p2p-2',content:query.tag_content,rules:'tag-114',capacity:2};
    const openHost=f.user('OpenDuels'),tagHost=f.user('OpenTags');
    const openDuel=f.invoke(openHost,'create',{...duel,listed:true});
    const openTag=f.invoke(tagHost,'create',{...tag,listed:true});
    const tour=f.invoke(f.user('OpenTournament'),'create',{...duel,rules:'public-tournament',capacity:34,listed:true});
    const privateRoom=f.invoke(f.user('CodeOnly'),'create',duel);
    f.invoke(f.user('WrongVersion'),'create',{...tag,content:'0123456789abcdef',listed:true});
    f.invoke(f.user('Busy'),'create',{...duel,listed:true});
    f.c.run("UPDATE online_rooms SET joinable=0 WHERE owner=(SELECT user_id FROM online_names WHERE name='Busy')");
    f.invoke(f.user('Expired'),'create',{...duel,listed:true});
    f.c.run("UPDATE online_rooms SET expires=1 WHERE owner=(SELECT user_id FROM online_names WHERE name='Expired')");
    f.invoke(f.user('NotABoolean'),'create',{...duel,listed:'false'});
    const rooms=()=>f.invoke(reader,'public_rooms',query).rooms;
    assert.deepEqual(rooms().map(r=>r.kind).sort(),[0,1,2]);
    assert.equal(rooms().find(r=>r.code===openDuel.code).name,'OpenDuels');
    assert.equal(rooms().find(r=>r.code===tour.code).capacity,34);
    const guest=f.user('Guest');
    f.invoke(guest,'join',{...tag,code:openTag.code});
    assert(!rooms().some(r=>r.code===openTag.code));
    f.invoke(guest,'leave',{generation:openTag.generation});
    assert(rooms().some(r=>r.code===openTag.code));
    f.invoke(tagHost,'lease',{joinable:false});
    assert(!rooms().some(r=>r.code===openTag.code));
    assert.throws(()=>f.invoke(guest,'join',{...tag,code:openTag.code}),/ROOM_BUSY/);
    assert.equal(f.invoke(guest,'join',{...duel,code:privateRoom.code}).members.length,2);
    assert.throws(()=>f.invoke(reader,'public_rooms',{...query,tag_content:'invalid'}),/BAD_PROFILE/);
});
test('300 players form 150 unique matches without losing their profiles',()=>{
    const f=fixture();const started=performance.now();
    for(let i=0;i<300;i++)f.invoke(f.user('Player'+i),'queue',profile);
    assert.equal(f.c.one('SELECT count(*) n FROM online_rooms').n,150);
    assert.equal(f.c.one('SELECT count(*) n FROM online_members').n,300);
    assert.equal(f.c.one('SELECT count(*) n FROM online_queue').n,0);
    assert.equal(f.c.one('SELECT count(*) n FROM online_names').n,300);
    console.log('300-player local SQLite admission ms:',Math.round(performance.now()-started));
});
test('Tag queues isolate team size and content; full rooms reject extra fighters',()=>{
    const f=fixture(),users=Array.from({length:5},(_,i)=>f.user('Fighter'+i));let result;
    for(const u of users.slice(0,4))result=f.invoke(u,'queue',{...profile,mode:'tag',rules:'2v2-114'});
    assert.equal(result.members.length,4);
    assert.throws(()=>f.invoke(users[4],'join',{...profile,code:result.code}),/ROOM_FULL/);
    assert.throws(()=>f.invoke(users[4],'join',{...profile,content:'other',code:result.code}),/INCOMPATIBLE_DATA/);
});
test('nicknames are unique and a failed claim cannot overwrite points',()=>{
    const f=fixture(),a=f.user('Goku'),b=f.user();
    assert.throws(()=>f.invoke(b,'nickname_set',{name:'goku'}),/NICKNAME_TAKEN/);
    assert.equal(f.invoke(a,'nickname_get').name,'Goku');
});
test('legacy nickname formats and numeric prefixes remain accepted',()=>{
    const f=fixture(),u=f.user();assert.equal(f.invoke(u,'nickname_set',{name:'123 Goku!'}).name,'123 Goku!');
    assert.throws(()=>f.invoke(u,'nickname_set',{name:'Player'}),/INVALID_NICKNAME/);
});
test('temporary ranked pause blocks new searches while an admitted battle can still settle',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f);f.c.run("INSERT INTO online_meta VALUES('ranked_paused','1')");
    assert.equal(f.invoke(a,'ranked_status').enabled,false);
    assert.throws(()=>f.invoke(f.user('Third'),'ranked_queue',{...profile,ruleset:'solo'}),/RANKED_NOT_ENABLED/);
    assert.equal(f.invoke(a,'ranked_forfeit',{match:id,reason:'local_quit'}).delta,-16);
    assert.equal(f.invoke(b,'ranked_heartbeat',{match:id,peer_gone:true}).delta,16);
});
test('the minimum client gate compares numeric revisions',()=>{
    assert.ok(clientAtLeast('0.1.39.5-R5.6','0.1.39.5-R5.6'));assert.ok(clientAtLeast('0.1.39.5-R5.10','0.1.39.5-R5.6'));
    assert.ok(!clientAtLeast('0.1.39.5-R5.5','0.1.39.5-R5.6'));assert.ok(!clientAtLeast('garbage','0.1.39.5-R5.6'));
    assert.ok(clientAtLeast('0.1.39.6','0.1.39.5-R5.8'));
    assert.ok(clientAtLeast('0.1.39.6','0.1.39.6'));
    assert.ok(!clientAtLeast('0.1.39.5-R99','0.1.39.6'));
    assert.ok(!clientAtLeast('0.1.39.6-dev','0.1.39.6'));
});
function rankedPair(f){const a=f.user('First'),b=f.user('Second');const args={...profile,ruleset:'solo'};
    f.invoke(a,'ranked_queue',args);const r=f.invoke(b,'ranked_queue',args);
    f.invoke(a,'ranked_heartbeat',{match:r.generation});f.invoke(b,'ranked_heartbeat',{match:r.generation});
    const admitted=f.c.one('SELECT a,b FROM ranked_matches WHERE id=?',r.generation);return {...admitted,id:r.generation};}
test('match found returns the same Ranked record as Profile in both queues, including newcomers', () => {
    for (const operation of ['queue', 'ranked_queue']) {
        const f = fixture(), veteran = f.user('Veteran'), newcomer = f.user('Newcomer');
        f.c.run("INSERT INTO ranked_players VALUES(?,'solo','Veteran',1000,18,7)", veteran);
        const args = {...profile, ruleset:'solo'};
        assert.equal(f.invoke(veteran, operation, args).state, 'waiting');
        const room = f.invoke(newcomer, operation, args);
        assert.equal(room.members.length, 2);
        for (const [user, name] of [[veteran, 'Veteran'], [newcomer, 'Newcomer']]) {
            const member = room.members.find(row => row.name === name);
            const record = f.invoke(user, 'ranked_status');
            assert.deepEqual([member.wins, member.losses], [record.wins, record.losses]);
            assert.deepEqual([member.wins, member.losses], user === veteran ? [18,7] : [0,0]);
        }
        assert.equal(room.members.find(row => row.name === 'Veteran').rating, operation === 'ranked_queue' ? 1000 : undefined);
    }
});
test('ranked matchmaking leaves a veteran waiting and matches the closest rating first',()=>{
    const f=fixture(),veteran=f.user('Veteran'),eligible=f.user('Eligible'),closest=f.user('Closest'),newcomer=f.user('Newcomer');
    const args={...profile,ruleset:'solo'};
    for(const [id,points] of [[veteran,1700],[eligible,1095],[closest,980]])
        f.c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo',?,?)",id,'Test',points);
    for(const u of [veteran,eligible,closest])assert.equal(f.invoke(u,'ranked_queue',args).state,'waiting');
    const room=f.invoke(newcomer,'ranked_queue',args);
    assert.deepEqual(room.members.map(m=>m.name).sort(),['Closest','Newcomer']);
    assert.equal(f.invoke(veteran,'ranked_queue',args).state,'waiting');
});

test('ranked rating tolerance increases gradually after both players have waited',()=>{
    const f=fixture(),a=f.user('WaitingOne'),b=f.user('WaitingTwo');
    const args={...profile,ruleset:'solo'};
    f.c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo',?,?)",b,'WaitingTwo',1150);
    assert.equal(f.invoke(a,'ranked_queue',args).state,'waiting');
    assert.equal(f.invoke(b,'ranked_queue',args).state,'waiting');
    f.tick(20000);
    assert.equal(f.invoke(b,'ranked_queue',args).members.length,2);
});

test('ranked rooms return the rating and record of the two competitors only',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f);
    f.c.run("UPDATE ranked_players SET rating=1499,wins=15,losses=4 WHERE user_id=?",a);
    f.c.run("UPDATE ranked_players SET rating=0 WHERE user_id=?",b);
    const room=f.invoke(a,'get');
    assert.deepEqual(room.members.map(m=>m.rating).sort((x,y)=>x-y),[0,1499]);
    assert.deepEqual(room.members.map(m=>[m.rating,m.wins,m.losses]).sort((x,y)=>x[0]-y[0]),[[0,0,0],[1499,15,4]]);
    const observer=f.user('Observer');
    const casual=f.invoke(observer,'create',profile);
    assert.equal(casual.members[0].rating,undefined);
    assert.deepEqual([casual.members[0].wins,casual.members[0].losses],[0,0]);
    assert.equal(room.generation,id);
});
test('a quitter loses points, the connected player gains, and repeated settlement is idempotent',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f);
    assert.equal(f.invoke(a,'ranked_forfeit',{match:id,reason:'local_quit'}).delta,-16);
    assert.equal(f.invoke(b,'ranked_heartbeat',{match:id,peer_gone:true}).delta,16);
    assert.equal(f.invoke(a,'ranked_forfeit',{match:id,reason:'local_quit'}).delta,-16);
    assert.equal(f.c.one('SELECT count(*) n FROM ranked_history').n,2);
    assert.equal(f.invoke(b,'ranked_status',{ruleset:'solo'}).rating,1016);
});
test('missing transport alone cannot punish a still-heartbeating opponent',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f);f.tick(20000);
    assert.equal(f.invoke(a,'ranked_heartbeat',{match:id,peer_gone:true}).state,'waiting');
    f.invoke(b,'ranked_heartbeat',{match:id});assert.equal(f.c.one('SELECT count(*) n FROM ranked_history').n,0);
    f.tick(46000);assert.equal(f.invoke(a,'ranked_heartbeat',{match:id,peer_gone:true}).delta,16);
    assert.equal(f.invoke(b,'ranked_heartbeat',{match:id}).delta,-16);
});
test('normal results require both matching authenticated reports',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f),digest='b'.repeat(64);
    assert.equal(f.invoke(a,'ranked_report',{match:id,outcome:1,digest}).state,'waiting');
    assert.equal(f.invoke(b,'ranked_report',{match:id,outcome:1,digest}).delta,16);
    assert.equal(f.invoke(a,'ranked_report',{match:id,outcome:1,digest}).delta,-16);
});
test('pruning retires only transient state after an hour and retains ranking/history',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f);f.invoke(a,'ranked_forfeit',{match:id,reason:'local_quit'});
    f.tick(3599999);f.c.prune();assert.equal(f.c.one('SELECT count(*) n FROM online_rooms').n,1);
    f.tick(1);f.c.prune();assert.equal(f.c.one('SELECT count(*) n FROM online_rooms').n,0);
    assert.equal(f.c.one('SELECT count(*) n FROM online_names').n,2);
    assert.equal(f.c.one('SELECT count(*) n FROM ranked_history').n,2);
});
test('weekly rollover occurs Sunday 23:59 Argentina, without resetting ratings',()=>{
    const before=Date.parse('2026-11-09T02:58:59Z'),after=Date.parse('2026-11-09T02:59:00Z');
    assert.equal(seasonAt(before),'2026-11-01');assert.equal(seasonAt(after),'2026-11-08');
    const f=fixture(),{a,id}=rankedPair(f);f.invoke(a,'ranked_forfeit',{match:id,reason:'local_quit'});
    const rating=f.invoke(a,'ranked_status').rating;f.tick(7*86400000);assert.equal(f.invoke(a,'ranked_status').rating,rating);
});
test('private lobbies, duels and Tag hold a one hour lease and tournament discovery seats 22',()=>{
    const f=fixture();
    for(const mode of ['duel','tag','lobby']){
        const host=f.user(mode),capacity=mode==='lobby'?22:mode==='tag'?10:2;
        const room=f.invoke(host,'create',{...profile,mode,capacity});
        if(mode==='lobby'){
            for(let i=1;i<22;i++) assert.equal(f.invoke(f.user('Guest '+i),'join',{...profile,code:room.code}).members.length,i+1);
            assert.throws(()=>f.invoke(f.user('Overflow'),'join',{...profile,code:room.code}),/ROOM_FULL/);
        }
        f.tick(3599999);
        assert.equal(f.invoke(host,'get').generation,room.generation);
        f.invoke(host,'lease',{generation:room.generation});
        f.tick(3599999);f.c.prune();
        assert.equal(f.invoke(host,'get').generation,room.generation);
        f.tick(1);f.c.prune();
        assert.equal(f.invoke(host,'get').state,'none');
    }
});

function finishRanked(f, first, second, winner, forfeit=false, afterAdmission){
    const args={...profile,ruleset:'solo'};
    f.invoke(first,'ranked_queue',args);
    const {generation:match}=f.invoke(second,'ranked_queue',args);
    assert.ok(match);
    afterAdmission?.();
    const {a,b}=f.c.one('SELECT a,b FROM ranked_matches WHERE id=?',match);
    f.invoke(a,'ranked_heartbeat',{match});
    f.invoke(b,'ranked_heartbeat',{match});
    const digest='c'.repeat(64),outcome=winner===a?0:winner===b?1:2;
    if(forfeit)f.invoke(winner===a?b:a,'ranked_forfeit',{match,reason:'local_quit'});
    else{
        f.invoke(a,'ranked_report',{match,outcome,digest});
        f.invoke(b,'ranked_report',{match,outcome,digest});
    }
    const result=f.invoke(first,'ranked_heartbeat',{match});
    f.invoke(a,'leave',{generation:match});
    f.tick(60000);
    return {result,match};
}

test('streaks preserve win rewards but losses depend on opponent rating',()=>{
    const f=fixture(),a=f.user('Rising');
    f.c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo','Rising',1000)",a);
    f.c.run("INSERT INTO online_meta VALUES('ranked_scoring','streak')");
    for(let i=0;i<20;i++){
        const opponent=f.user('Opponent'+i);
        f.c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo','Opponent',?)",opponent,f.invoke(a,'ranked_status').rating);
        assert.equal(finishRanked(f,a,opponent,a,false,()=>f.c.run("UPDATE ranked_players SET rating=0 WHERE user_id=?",opponent)).result.delta,13+2*i);
    }
    let status=f.invoke(a,'ranked_status');
    assert.equal(status.rating,1640);
    assert.equal(status.streak_wins,20);
    assert.equal(status.streak_points,640);
    const victor=f.user('Rival');
    f.c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo','Rival',?)",victor,status.rating);
    const result=finishRanked(f,a,victor,victor,false,()=>f.c.run("UPDATE ranked_players SET rating=0 WHERE user_id=?",victor)).result;
    assert.equal(result.delta,-32);
    assert.equal(result.rating,1608);
    status=f.invoke(a,'ranked_status');
    assert.equal(status.streak_wins,0);
    assert.equal(status.streak_points,0);
    const fresh=f.user('Fresh');
    f.c.run("INSERT INTO ranked_players(user_id,ruleset,name,rating) VALUES(?,'solo','Fresh',?)",fresh,status.rating);
    assert.equal(finishRanked(f,a,fresh,a).result.delta,13);
});

test('new streak players start at zero without resetting existing accounts',()=>{
    const f=fixture(),a=f.user('NewA'),b=f.user('NewB');
    f.c.run("INSERT INTO online_meta VALUES('ranked_scoring','streak')");
    assert.equal(f.invoke(a,'ranked_status').rating,0);
    const result=finishRanked(f,a,b,a).result;
    assert.equal(result.rating,13);
    assert.equal(f.invoke(b,'ranked_status').rating,0);
});

test('repeat departures settle the winner points and record the result without a review',()=>{
    const f=fixture(),a=f.user('Stayer'),b=f.user('Leaver');
    f.c.run("INSERT INTO online_meta VALUES('ranked_scoring','streak')");
    assert.equal(finishRanked(f,a,b,a,true).result.delta,13);
    assert.equal(finishRanked(f,b,a,a,true).result.delta,0);
    const before=f.invoke(a,'ranked_status');
    const {match,result}=finishRanked(f,a,b,a,true);
    assert.equal(result.under_review,false);
    assert.equal(result.delta,17);
    assert.equal(f.c.one('SELECT reason FROM ranked_reviews WHERE match_id=?',match),undefined);
    assert.equal(f.invoke(a,'ranked_status').rating,before.rating+17);
    assert.equal(f.invoke(a,'ranked_status').streak_wins,before.streak_wins+1);
    assert.equal(f.invoke(b,'ranked_heartbeat',{match}).delta,0);
    assert.equal(f.c.one('SELECT count(*) n FROM ranked_history WHERE match_id=?',match).n,2);
});

test('streak draws preserve the streak and older admitted games settle under Elo',()=>{
    const f=fixture(),{a,b,id}=rankedPair(f);
    f.c.run("INSERT INTO online_meta VALUES('ranked_scoring','streak')");
    assert.equal(f.invoke(a,'ranked_forfeit',{match:id,reason:'local_quit'}).delta,-16);
    f.invoke(a,'leave',{generation:id});
    f.tick(30001);
    assert.equal(finishRanked(f,a,b,a).result.delta,13);
    assert.equal(finishRanked(f,a,b,null).result.delta,0);
    assert.equal(f.invoke(a,'ranked_status').streak_wins,1);
});

test('both costume grants stay with their respective accounts and are advertised to spectators', () => {
    const f = fixture();
    const owner = f.user('CostumeOwner');
    const rival = f.user('CostumeRival');
    const viewer = f.user('CostumeViewer');
    const costume = 'gohan-black-saiyaman';
    const rivalCostume = 'videl-great-saiyawoman';
    assert.throws(() => f.c.setCostumeAccess({user:owner.slice(0,8),costume,enabled:true}), /BAD_ACCOUNT/);
    assert.deepEqual(f.invoke(rival, 'costume_access').costumes, []);
    assert.deepEqual(f.c.setCostumeAccess({user:owner,costume,enabled:true}), {costume, enabled:true});
    f.c.setCostumeAccess({user:rival,costume:rivalCostume,enabled:true});
    assert.deepEqual(f.invoke(owner, 'costume_access').costumes, [costume]);
    assert.deepEqual(f.invoke(rival, 'costume_access').costumes, [rivalCostume]);
    assert.deepEqual(f.invoke(viewer, 'costume_access').costumes, []);
    const room = f.invoke(owner, 'create', {...profile, capacity:4, public:true});
    f.invoke(rival, 'join', {...profile, code:room.code});
    f.invoke(viewer, 'join', {...profile, code:room.code, role:'spectator'});
    const members = f.invoke(viewer, 'get').members;
    assert.deepEqual(members.find(row => row.name === 'CostumeOwner').costumes, [costume]);
    assert.deepEqual(members.find(row => row.name === 'CostumeRival').costumes, [rivalCostume]);
    assert.equal(members.find(row => row.name === 'CostumeViewer').costumes, undefined);
    assert.ok(members.every(row => row.user_id === undefined));
    f.c.setCostumeAccess({user:owner,costume,enabled:false});
    assert.equal(f.invoke(rival, 'get').members.find(row => row.name === 'CostumeOwner').costumes, undefined);
    assert.deepEqual(f.invoke(rival, 'costume_access').costumes, [rivalCostume]);
});
