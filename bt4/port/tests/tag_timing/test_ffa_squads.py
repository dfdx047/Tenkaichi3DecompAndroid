"""A Free for All in teams (the Local Room's "Teams" and "Team Size", port_tbo.c): test_ffa_result.py's fixture and
checks again, its TagBattle_Allied mock replaced by one that also knows the teams, then checks of the teams' ends."""
from pathlib import Path
import os, re, shutil, subprocess, tempfile
wt = Path(__file__).resolve().parents[4]
orig = (wt / 'bt4/port/tests/tag_timing/test_ffa_result.py').read_text()
# the original fixture and checks, verbatim
fixture = re.search(r"fixture = r'''(.*?)'''", orig, re.S).group(1)
checks = re.search(r"checks = r'''(.*?)'''", orig, re.S).group(1)
root = wt / 'bt4'
source = (root / 'src/battle/btl_seq.c').read_text(encoding='utf-8')
start = source.index('s32 BtlSeq_CheckBattleEnd(void)')
end = source.index('\n}\n', start) + 3
header = re.sub(r'/\*.*?\*/', '', (root / 'include/battle/battle.h').read_text(), flags=re.S)
defines = '\n'.join(line for line in header.splitlines() if re.match(r'#define (BTL_RESULT_|BTL_REASON_|BATTLE_FLAG_)', line))
fixture = fixture.replace('static int TagBattle_Allied(int a,int b){return ffa?a==b:teams[a]==teams[b];}\n', '')
fixture += r'''
static int squads,squad[10];
static int TagBattle_Allied(int a,int b){
    if(!ffa)return teams[a]==teams[b];
    if(squads&&a>=0&&b>=0&&a<count&&b<count)return squad[a]==squad[b];
    return a==b;
}
'''
checks = checks.replace('int main(void){', 'static void classic(void){', 1)
squad_checks = r'''
static void teams_of(int n,int size){reset();count=n;squads=1;for(int i=0;i<n;i++){squad[i]=i/size;teams[i]=(i/size)&1;hp[i]=100;}}
int main(void){
    classic();
    /* 5 teams of 2: all standing, a native KO flag is cleared */
    teams_of(10,2);result.winner=BTL_RESULT_WIN_P1;
    assert(!BtlSeq_CheckBattleEnd());assert(!result.winner&&winner==-1);
    /* one fighter of each team left: still on */
    teams_of(10,2);for(int i=0;i<10;i+=2)hp[i]=0;assert(!BtlSeq_CheckBattleEnd());
    /* only team 3 (actors 4, 5) left, with or without a native flag */
    for(int preflag=0;preflag<2;preflag++){
        teams_of(10,2);for(int i=0;i<10;i++)if(i!=4&&i!=5)hp[i]=0;
        if(preflag)result.winner=BTL_RESULT_WIN_P2;
        assert(BtlSeq_CheckBattleEnd()==1);assert(winner==4||winner==5);assert(result.reason==BTL_REASON_KO);
        assert(result.winner==BTL_RESULT_WIN_P1); /* (team 3 sits in column 0) */
    }
    /* team 3 left with its first fighter down: the winner is its standing one */
    teams_of(10,2);for(int i=0;i<10;i++)if(i!=5)hp[i]=0;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==5);
    /* time-out: the team with the most health together wins, at its first standing fighter */
    teams_of(6,2);timeup=1;hp[0]=0;hp[1]=150;hp[2]=100;hp[3]=40;hp[4]=60;hp[5]=60;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==1&&result.reason==BTL_REASON_TIME_UP);
    /* time-out with two teams level: a draw */
    teams_of(6,2);timeup=1;hp[0]=100;hp[1]=100;hp[2]=150;hp[3]=50;hp[4]=10;hp[5]=0;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==-1&&result.winner==BTL_RESULT_DRAW);
    /* one strong fighter alone loses to a team with more health together */
    teams_of(9,3);timeup=1;for(int i=0;i<9;i++)hp[i]=50;hp[0]=140;hp[1]=hp[2]=0;hp[8]=0;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==3);
    /* 3 teams of 3: teams 1 and 3 out, team 2 wins */
    teams_of(9,3);for(int i=0;i<9;i++)if(i<3||i>=6)hp[i]=0;hp[3]=0;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==4&&result.winner==BTL_RESULT_WIN_P2);
    /* everyone down at once: a draw */
    teams_of(10,2);for(int i=0;i<10;i++)hp[i]=0;result.winner=BTL_RESULT_WIN_P1;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==-1&&result.winner==BTL_RESULT_DRAW);
    /* ten fighters alone (a local Free for All of ten): the last one standing wins */
    reset();count=10;for(int i=0;i<10;i++)teams[i]=i&1;hp[9]=10;
    assert(BtlSeq_CheckBattleEnd()==1);assert(winner==9);
    puts("PASS FFA in teams: last team standing, native KO flags, team health at time-out, ties, ten alone");
    return 0;
}
'''
compiler = os.environ.get('CC') or shutil.which('cc') or shutil.which('gcc')
with tempfile.TemporaryDirectory(prefix='bt4-squads-') as directory:
    folder = Path(directory)
    path = folder / 'result.c'
    exe = folder / ('result.exe' if os.name == 'nt' else 'result')
    path.write_text(defines + '\n' + fixture + '\n' + source[start:end] + '\n' + checks + '\n' + squad_checks)
    subprocess.run([compiler, '-std=c99', '-Wall', '-Werror', str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
