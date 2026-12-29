"""Compare bounded gameplay behaviours with local pinned PC and Quest sources."""
import argparse
from pathlib import Path
import subprocess as sp
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def source(repo, revision, path):
    return sp.check_output(['git', '-C', repo, 'show', revision + ':' + path], text=True)


def compare(tmp, mod, wrapper, reference):
    obj = tmp / (mod + '.o')
    native = f'#define MOD_ID "{mod}"\n#define MOD_VERSION "test"\n#include "mods/{mod}/mod.c"\n' + wrapper
    sp.run(['clang', '-std=gnu11', '-I.', '-Isdk', '-Itests', '-x', 'c', '-', '-c', '-o', obj],
           cwd=ROOT, input=native, text=True, check=True)
    sp.run(['clang++', '-std=c++17', '-include', 'cassert', '-include', 'cmath', '-x', 'c++', '-', '-x', 'none', obj, '-o', tmp/mod],
           input=reference, text=True, check=True)
    sp.run([tmp/mod], check=True)


def run(args, tmp):
    jd = source(args.jdfixer, '172dda2e0ddaec71a60d635836fcbfd2ea895d42', 'src/utils.cpp')
    compare(tmp, 'jump-distance', 'float actual(float d,float s,int p){return bounded(d,s,p);}',
            jd[jd.index('static float BoundDistance'):jd.index('static constexpr float startHalf')] + '''
extern "C" float actual(float,float,int);
int main() {
    float low[]={6,7,8}, high[]={15,12,10};
    for(int p=0;p<3;p++) for(int s=2;s<=60;s++) for(int t=1;t<=1000;t++) {
        float d=t/1000.f;
        assert(actual(d,s,p+1)==BoundDuration(d,low[p],high[p],s));
    }
}
''')
    print('QuestJDFixer: 177000 half-jump durations matched')
    spin = source(args.trick, 'd9d48fd2431262b3d055a7f6bbfd70b5cc2a2280', 'TrickSaber/Tricks/SpinTrick.cs')
    # Translate only the C# pressure expression; normalize out frame rate and base speed.
    expression = spin.split('if (!_isVelocityDependent) _finalSpinSpeed *= ')[1].split(';')[0].replace('Math.Pow', 'std::pow')
    compare(tmp, 'trick-saber', '''
float actual(int hand,int setting,float value) {
    analog.now=1; left_spin.now=right_spin.now=5;
    if(hand) right_spin.now=setting; else left_spin.now=setting;
    return rate(hand,value);
}''', '''
extern "C" float actual(int,int,float);
int main() {
    float base[]={2,1,3,-2,-3,0};
    for(int hand=0;hand<2;hand++) for(int i=0;i<6;i++) for(int t=0;t<=1000;t++) {
        float Value=t/1000.f;
        float response=''' + expression + ''';
        assert(std::fabs(actual(hand,i,Value)-base[i]*response)<1e-6f);
    }
}
''')
    print('PC TrickSaber: 12012 normalized pressure samples matched')
    notes = source(args.counters, 'b9d093c82ba989abf0651693dded49f0fb36167d', 'Counters+/Counters/NotesCounter.cs')
    # Compile the two event bodies with inert UI and minimal data fields.
    events = notes[notes.index('public void OnNoteCut'):notes.index('private void RefreshText')]
    events = events.replace('public void', 'void').replace('ColorType.None', '-1')
    compare(tmp, 'counters', '''
static void ignore(void *s,void *n,const void *m) {}
static void ignore_cut(void *s,void *n,const char *i,const void *m) {}
int actual(int color,int good,int missed) {
    int *data=&color; char info[]={good,1,1,0};
    o_cut=ignore_cut; o_missed=ignore; f_note=f_color=0;
    f_direction=HEADER; f_speed=HEADER+1; f_saber=HEADER+2; f_soon=HEADER+3;
    if(missed) hk_missed(NULL,&data,NULL); else hk_cut(NULL,&data,info,NULL);
    return g_good*10000+g_total;
}''', '''
struct NoteData { int colorType; }; struct NoteCutInfo { bool allIsOK; };
int allCuts,goodCuts;
void RefreshText() {}
extern "C" int actual(int,int,int);
''' + events + '''
int main() {
    for(int color=-1;color<=1;color++) for(int good=0;good<2;good++) for(int miss=0;miss<2;miss++) {
        if(miss) OnNoteMiss({color}); else OnNoteCut({color},{bool(good)});
        assert(actual(color,good,miss)==goodCuts*10000+allCuts);
    }
}
''')
    print('PC Counters+: 12 cumulative cut/miss transitions matched')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('jdfixer', 'trick', 'counters'):
        parser.add_argument(name, type=Path)
    with tempfile.TemporaryDirectory() as folder:
        run(parser.parse_args(), Path(folder))
