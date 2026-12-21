/* Passwords are submitted over the existing HTTPS transport, outside the game thread. */
static int cloudAccountTick(){
    int action;
    unsigned revision;
    std::string name, password;
    {
        std::lock_guard<std::mutex> guard(state.lock);
        action=state.accountCommand;
        if(!action)return 0;
        state.accountCommand=0;
        revision=state.accountRevision;
        name.swap(state.accountName);
        password.swap(state.accountPassword);
    }
    auto &identity=identities[2];
    const bool signIn=action==BT4_ACCOUNT_SIGN_IN;
    const bool resume=action==BT4_ACCOUNT_RESUME;
    const bool guest=action==BT4_ACCOUNT_GUEST;
    const bool local=identitySlotFor(identity,cloudPreview()?"cloudflare-v5-diostube-preview":"cloudflare-v5");
    const auto prior=identity.user;
    Sj answer;
    long status=0;
    bool ok=false;
    if(local&&(signIn||cloudAuthenticate(&status,!resume,&answer))){
        if(guest)ok=true;
        else if(resume)ok=http("/v5/auth/password",{{"action","resume"}},true,answer,false,cloudHost,&identity.access,false,&status);
        else ok=http("/v5/auth/password",{{"action",signIn?"login":"register"},{"name",name},{"password",password}},
                     !signIn,answer,false,cloudHost,&identity.access,false,&status);
    }
    std::fill(password.begin(),password.end(),0);
    cloudRecordBan(answer);
    std::lock_guard<std::mutex> guard(state.lock);
    if(revision!=state.accountRevision)return 0;
    if(ok&&(guest||resume||cloudStoreSession(answer))){
        return !resume&&identity.user!=prior?2:1;
    }
    const auto error=str(answer,"error");
    const bool restricted=error=="ACCOUNT_BANNED"||error=="ACCOUNT_UNAVAILABLE";
    const bool expired=error=="AUTH_REQUIRED"||error=="INVALID_MIGRATION_PROOF";
    if(!resume&&SDL_getenv("BT4_SIGNAL_DIAGNOSTICS"))
        fprintf(stderr,"BT4 login action=%d http=%ld local=%d restricted=%d expired=%d\n",
                action,status,int(local),int(restricted),int(expired));
    state.accountStatus=resume?BT4_ONLINE_LOGIN_IDLE:
        !local?BT4_ONLINE_LOGIN_LOCAL:
        restricted?BT4_ONLINE_LOGIN_DENIED:
        expired?BT4_ONLINE_LOGIN_REAUTH:
        status==429||error=="RATE_LIMITED"?BT4_ONLINE_LOGIN_WAIT:
        status>=500||error=="SERVICE_UNAVAILABLE"||error=="MIGRATION_IN_PROGRESS"?BT4_ONLINE_LOGIN_SERVER:
        status==0?BT4_ONLINE_LOGIN_OFFLINE:
        error=="NICKNAME_TAKEN"?BT4_ONLINE_LOGIN_NAME_TAKEN:
        error=="ACCOUNT_NAME_MISMATCH"?BT4_ONLINE_LOGIN_NAME_MISMATCH:
        error=="ACCOUNT_ALREADY_REGISTERED"?BT4_ONLINE_LOGIN_REGISTERED:
        error=="AUTH_INVALID_CREDENTIALS"?BT4_ONLINE_LOGIN_FAILED:BT4_ONLINE_LOGIN_UNAVAILABLE;
    return 0;
}
