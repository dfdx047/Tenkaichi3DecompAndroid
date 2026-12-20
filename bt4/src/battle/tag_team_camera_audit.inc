/* Exercises the same camera, freeze and damage paths used in a real battle. */
static s32 TagAudit_CameraPolicy(void){
    extern void BtlSuper_RequestHitStop(BtlMgrChr *,s32),BtlMembers_UpdateQueuedDamage(void);
    s32 i,k,hp[10],grabTarget;
    s32 victim=-1,otherEnemy=-1,ally=-1;
    for(i=1;i<BtlChar_GetCount();++i){
        if(TagBattle_Allied(0,i)){
            if(ally<0)ally=i;
        }else if(victim<0)victim=i;
        else if(otherEnemy<0)otherEnemy=i;
    }
    if(victim<0||otherEnemy<0||ally<0)return 1;
    sTagAuditChecks=sTagAuditFailures=0;
    TagAudit_Clear();TagBattle_ResetPairs();
    for(i=0;i<BtlChar_GetCount();++i)BtlChar_Get(i)->action=0xB;
    {
        extern void TagBattle_CycleCameraTarget(s32),TagBattle_FocusEnemy(s32);
        extern s32 TagBattle_Focus(s32);
        extern void BtlChar_ToggleHeldFlag(BtlMgrChr *,s32);
        for(s32 j=0;j<TagBattle_Count()&&TagBattle_Focus(0)<0;++j)TagBattle_CycleCameraTarget(0);
        for(k=0;k<120;++k){
            BtlChar_UpdateLockOn(BtlChar_Get(0));
            BtlChar_SetHeldFlag(BtlChar_Get(0),5);
            BtlChar_SetFlag(BtlChar_Get(0),5);
            BtlChar_ToggleHeldFlag(BtlChar_Get(0),5);
            TagAudit_Check("ally_focus_rejects_every_enemy_lock_on_writer",!BtlChar_TestFlag(BtlChar_Get(0),5));
        }
        BtlChar_SetHeldFlag(BtlChar_Get(0),5);
        TagAudit_Check("ally_focus_does_not_reacquire_enemy",!BtlChar_TestFlag(BtlChar_Get(0),5));
        TagBattle_FocusEnemy(0);BtlChar_SetHeldFlag(BtlChar_Get(0),5);
        TagAudit_Check("enemy_focus_restores_normal_lock_on",BtlChar_TestFlag(BtlChar_Get(0),5));
    }
    grabTarget=TagBattle_Target(0);BtlChar_Get(0)->action=0xB4;
    TagBattle_CycleTarget(0);
    TagAudit_Check("grab_approach_keeps_original_target",TagBattle_Target(0)==grabTarget&&!TagBattle_SetTarget(0,otherEnemy));
    TagBattle_ReservePair(0,victim);
    for(k=0;k<18;++k)TagBattle_UpdatePairs();
    TagAudit_Check("grab_approach_retains_pair_until_contact",TagBattle_Pair(0)==victim&&TagBattle_Pair(victim)==0);
    BtlChar_Get(0)->action=0xB7;BtlChar_Get(victim)->action=0xBF;
    for(k=0;k<18;++k)TagBattle_UpdatePairs();
    TagAudit_Check("grab_contact_retains_actual_victim",TagBattle_Pair(0)==victim);
    BtlChar_Get(0)->action=0xB;
    for(k=0;k<7;++k)TagBattle_UpdatePairs();
    TagAudit_Check("orphaned_victim_does_not_keep_pair_locked",TagBattle_Pair(0)<0&&TagBattle_Pair(victim)<0);
    TagAudit_Clear();TagBattle_ResetPairs();
    for(i=0;i<BtlChar_GetCount();++i)BtlChar_Get(i)->action=0xB;
    for(s32 action=0xEC;action<=0xF8;++action){
        BtlChar_Get(0)->action=action;
        BtlChar_SetFlag(BtlChar_Get(0),0x125);
        BtlChars_UpdateFreeze();
        TagAudit_Check("transformation_keeps_every_other_fighter_active",TagBattle_Preparing(0));
        for(i=1;i<BtlChar_GetCount();++i)TagAudit_Check("transformation_does_not_freeze_opponents",!BtlChar_Get(i)->freeze);
    }
    BtlChar_Get(0)->action=0xB;
    TagAudit_Clear();
    BtlChar_Get(0)->action=0x105;BtlSuper_RequestHitStop(BtlChar_Get(0),0);BtlChars_UpdateFreeze();
    TagAudit_Check("shared_preparation_owner",TagBattle_DefaultCutOwner()==0);
    for(i=0;i<BtlChar_GetCount();++i){
        TagAudit_Check("preparation_camera_remains_private",TagBattle_CameraActor(i)==i);
        TagAudit_Check("preparation_keeps_outsiders_active",!BtlChar_Get(i)->freeze);
    }
    TagAudit_Clear();TagBattle_ReservePair(0,victim);
    BtlChar_Get(0)->action=0x12E;BtlChar_Get(victim)->action=0x13A;BtlChars_UpdateFreeze();
    TagAudit_Check("impact_has_no_global_owner",TagBattle_DefaultCutOwner()<0);
    TagAudit_Check("attacker_and_victim_share_attacker_camera",TagBattle_CameraActor(0)==0&&TagBattle_CameraActor(victim)==0);
    TagAudit_Check("victim_cannot_replace_attacker_camera",!TagBattle_CutVisible(victim,0)&&!TagBattle_CutVisible(victim,1));
    for(i=1;i<BtlChar_GetCount();++i){
        if(i==victim)continue;
        TagAudit_Check("outsider_keeps_own_camera",TagBattle_CameraActor(i)==i);
        TagAudit_Check("outsider_keeps_control",!BtlChar_Get(i)->freeze);
    }
    BtlChar_Get(ally)->action=0x105;BtlSuper_RequestHitStop(BtlChar_Get(ally),0);BtlChars_UpdateFreeze();
    TagAudit_Check("second_preparation_preserves_existing_pair",TagBattle_CameraActor(0)==0&&TagBattle_CameraActor(victim)==0&&!BtlChar_Get(0)->freeze&&!BtlChar_Get(victim)->freeze);
    TagAudit_Check("second_preparation_keeps_free_fighters_independent",TagBattle_CameraActor(otherEnemy)==otherEnemy&&!BtlChar_Get(otherEnemy)->freeze);
    TagAudit_Clear();for(i=0;i<BtlChar_GetCount();++i)BtlChar_Get(i)->action=0xB;
    for(k=0;k<7;++k)TagBattle_UpdatePairs();BtlChars_UpdateFreeze();
    TagAudit_Check("released_pair_and_camera",TagBattle_Pair(0)<0&&TagBattle_CameraActor(victim)==victim);
    TagAudit_Check("damage_destination_survives_pair_release",TagBattle_DamageTarget(0)==victim);
    TagBattle_SetTarget(0,otherEnemy);
    for(i=0;i<BtlChar_GetCount();++i)hp[i]=BtlMember_GetActiveGauge(BtlChar_Get(i))->health;
    /* BtlMemberQueue is the shared documented fighter + 0xD94 block. */
    {s32 *q=(s32 *)((u8 *)BtlChar_Get(0)+0xD94);q[1]=500;q[4]=0x80;}
    BtlChar_SetHeldFlag(BtlChar_Get(0),0x8C);BtlMembers_UpdateQueuedDamage();
    TagAudit_Check("retarget_cannot_redirect_pending_damage",BtlMember_GetActiveGauge(BtlChar_Get(victim))->health<hp[victim]);
    for(i=0;i<BtlChar_GetCount();++i)if(i!=victim)TagAudit_Check("pending_damage_never_hits_other_actors",BtlMember_GetActiveGauge(BtlChar_Get(i))->health==hp[i]);
    TagAudit_Check("damage_lock_cleared_after_flush",TagBattle_DamageTarget(0)<0);
    BtlChar_Get(ally)->action=0x108;
    TagAudit_Check("projectile_impact_keeps_victim_view",TagBattle_CameraActor(otherEnemy)==otherEnemy&&TagBattle_CameraActor(0)==0&&TagBattle_Pair(otherEnemy)<0);
    BtlChar_Get(ally)->action=0xB;TagBattle_UpdatePairs();
    TagAudit_Check("projectile_camera_released",TagBattle_CameraActor(otherEnemy)==otherEnemy);
    printf("tag camera audit: checks=%d failures=%d\n",sTagAuditChecks,sTagAuditFailures);return sTagAuditFailures;
}
