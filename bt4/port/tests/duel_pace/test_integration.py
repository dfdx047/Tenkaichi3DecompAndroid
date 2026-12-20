"""Compile the actual GS decision entry points against controlled clocks and session flags."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
gs=Path(__file__).resolve().parents[2]/'src'/'gs'
s=(gs/'gs_draw.c').read_text()
code=r'''
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
static int online, warp, spec, tag, delay, gPortOverlayOpen, gsSkipFrame, sSkipRun;
static int battle;
int PortPanels_BattleActive(void){return battle;}
static unsigned sSkipped,gGsFrame;
volatile int gPortNetWindowClose;
int Port_NetActive(void){return online;}
int Port_NetWarp(void){return warp;}
int Port_NetSpectating(void){return spec;}
int Port_TagBattleRenderActive(void){return tag;}
int Port_TagCatchup(void){return tag;}
int Port_PaceBehindUs(void){return delay;}
unsigned long long Port_BlankNs(void){return 14634517;}
int GsDraw_FrameSkip(void){return 0;}
'''
code+=s[s.index('#include "duel_pace.h"'):s.index('void GsGpu_FrameEnd(void) {')]
code+=r'''
int main(void){
    uint64_t now=0;unsigned live=0;
    #define STEP(ns,wait) do {now+=(ns); live+=2; GsGpu_DuelBegin(now,live,wait,0);skip_decide();}while(0)
    /* A late menu frame must not cause a dropped first battle frame. */
    online=1;
    STEP(1,0);assert(!gsSkipFrame);
    STEP(55000000,0);assert(gsSkipFrame);
    battle=1;STEP(1,0);assert(!gsSkipFrame && sDuelMode==DUEL_FULL);
    STEP(2*Port_BlankNs(),0);assert(sDuelMode==DUEL_FULL);
    battle=0;STEP(1,0);assert(sDuelMode==DUEL_FULL);
    online=0;STEP(1,0);
    online=1;
    STEP(1,0);assert(!gsSkipFrame);
    STEP(55000000,0);assert(gsSkipFrame);
    STEP(3500000,0);assert(!gsSkipFrame && sDuelMode==DUEL_NATIVE);
    for(int i=0;i<80;i++)STEP(2*Port_BlankNs(),0);
    assert(sDuelMode==DUEL_FULL);
    for(int i=0;i<100;i++) {STEP(120000000,100000000);assert(!gsSkipFrame && sDuelMode==DUEL_FULL);}
    STEP(70000000,0);assert(gsSkipFrame);
    gPortOverlayOpen=1;STEP(50000000,0);assert(!gsSkipFrame);
    gPortOverlayOpen=0;STEP(50000000,0);assert(!gsSkipFrame);
    STEP(50000000,0);assert(gsSkipFrame);
    spec=1;STEP(60000000,0);assert(!gsSkipFrame && !sDuelActive);
    spec=0;warp=1;STEP(60000000,0);assert(!sDuelActive);
    warp=0;online=0;STEP(60000000,0);assert(!gsSkipFrame && !sDuelActive);
    tag=1;STEP(60000000,0);assert(gsSkipFrame && !sDuelActive);
    tag=0;STEP(60000000,0);assert(!gsSkipFrame);
    puts("PASS live duel, wait exclusion, offline F1 preference, overlay, spectator, warp and Tag handling");
}
'''
with TemporaryDirectory() as tmp:
    exe=Path(tmp)/'integration'
    subprocess.run(['gcc','-std=gnu99','-O2','-I',str(gs),'-fsanitize=undefined','-x','c','-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
