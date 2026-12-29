"""Compare native map helpers against pinned, local Quest sources. No game or network needed."""
import argparse
from pathlib import Path
import subprocess as sp
import tempfile

MAP = Path(__file__).resolve().parents[1] / 'map-mods'
ME = 'eafc097b355a30021d1491c5368187938aafe012'  # rcelyte/MappingExtensions 0.25.4, MIT
RS = 'edc529171b15aa968af6b0949ef6a6133ca0da7c'  # bsq-ports/tracks-rs, Tracks 2.5.4 Cargo.lock, LGPLv3


def lines(repo, rev, path):
    source = sp.check_output(['git', '-C', repo, 'show', rev + ':' + path], text=True).splitlines()
    return lambda first, last: '\n'.join(source[first-1:last])


def mapping(repo, tmp):
    # Keep the Quest expressions intact. Substitute just the game fields, vector and stock fallbacks.
    src = lines(repo, ME, 'src/main.cpp')
    lane = src(331, 337).replace('UnityEngine::Vector2(', '(').replace(
        'GlobalNamespace::StaticBeatmapObjectSpawnMovementData::kNoteLinesDistance', '.6f').rstrip(',') + ');'
    layer = src(359, 365).replace('self->_jumpOffsetYProvider->get_jumpOffsetY()', '0.f').replace(
        'self->_topLinesHighestJumpPosY', 'top').replace('self->_upperLinesHighestJumpPosY', 'upper').replace('lineLayer.value__', 'lineLayer')
    size = src(500, 515).replace('GlobalNamespace::StaticBeatmapObjectSpawnMovementData::get_layerHeight()', '.6f')
    program = '''
#include "quest_mapping.h"
#include <cassert>
struct Wall { int lineLayer=7, height=8; void decode(int type) {
''' + src(111, 115) + '''
}};
float lane(int noteLineIndex, int noteLinesCount, float result) {
''' + lane + '''
}
float layer(int lineLayer, float upper, float top, float result) {
''' + layer + '''
}
float rotation(int cutDirection, float result) {
''' + src(457, 461).replace('cutDirection.value__', 'cutDirection') + '''
}
int main() {
    for (int i=999; i<=4005001; ++i) {
        Wall ref; ref.decode(i); int y=7, h=8; quest_wall_v2(i,&y,&h);
        assert(ref.lineLayer==y && ref.height==h);
    }
    for (int i=-10000; i<=10000; ++i) {
        if (i<=-1000 || i>=1000) for (int count : {4,6}) assert(lane(i,count,99)==quest_line_x(i,count,.6f));
        assert(layer(i,1.4f,1.9f,99)==quest_layer_y(i,1.4f,1.9f,99));
        int32_t kind=0; float a=0; bool changed=quest_cut(i,&kind,&a);
        assert(rotation(i,999)==(changed?a:999));
        struct { struct {float x;} moveOffset; float obstacleWidth, obstacleHeight; } result={{0},i*.6f,0};
        struct { int height; } data={i}, *obstacleData=&data;
        float obstacleWidth=i;
''' + size + '''
        assert(result.obstacleWidth==quest_wall_width(i,.6f));
        if (i<=-1000 || i>=1000) assert(result.obstacleHeight==quest_precise_height(i,.6f));
    }
}
'''
    sp.run(['clang++', '-std=c++17', '-include', 'initializer_list', '-I', MAP, MAP.parent / 'quest/mapping.cpp', '-x', 'c++', '-', '-o', tmp/'mapping'], input=program, text=True, check=True)
    sp.run([tmp/'mapping'], check=True)
    print('Mapping: 4,004,003 V2 wall codes and 20,001 coordinate/angle inputs matched')


def colors(repo, tmp):
    src = lines(repo, RS, 'src/value_types.rs')
    spline = lines(repo, RS, 'src/point_definition/vector3_point_definition.rs')
    # Compile the actual Rust methods with a field-only Vec4 in place of glam.
    # Catmull-Rom is componentwise, so compare a single axis at a time.
    rust = '''
struct Vec4 { x:f32, y:f32, z:f32, w:f32 }
trait Lerp: Copy + std::ops::Add<Output=Self> + std::ops::Sub<Output=Self> + std::ops::Mul<f32, Output=Self> {
''' + src(32, 34) + '''
}
impl Lerp for f32 {}
impl Vec4 {
    fn new(x:f32,y:f32,z:f32,w:f32)->Self { Self{x,y,z,w} }
''' + src(97, 107) + '\n' + src(110, 165) + '''
fn curve(l_0:f32,l_sub_1:Option<f32>,r_0:f32,r_add_1:Option<f32>,time:f32)->f32 {
''' + spline(37, 50) + '''
    res_a
}
extern "C" {
    fn native(a:*const f32,b:*const f32,t:f32,out:*mut f32);
    fn axis(points:*const f32,t:f32)->f32;
}
fn main() {
    for prev in [None, Some(-2.), Some(7.)] { for next in [None, Some(3.), Some(-8.)] {
        let points = [prev.unwrap_or(1.25), 1.25, -0.75, next.unwrap_or(-0.75)];
        for i in -128..=384 {
            let t = i as f32 / 256.;
            let actual = unsafe { axis(points.as_ptr(), t) };
            let reference = curve(points[1],prev,points[2],next,t);
            assert!((actual-reference).abs()<1e-5, "{points:?} {t}: {actual} vs {reference}");
        }
    }}
    println!("Tracks: 9 spline neighbourhoods × 513 times matched (tolerance 1e-5)");
    let colors = [[1.,0.,0.,0.],[0.,1.,0.,1.],[0.,0.,1.,0.5],[0.,0.,0.,1.],[1.,1.,1.,1.],
                  [2.,0.1,1.2,1.5],[0.25,1.,1.,0.3],[0.9,0.2,0.1,0.4],[1.,0.,0.01,1.]];
    let vec = |c:[f32;4]| Vec4::new(c[0],c[1],c[2],c[3]);
    for a in colors { for b in colors { for i in -128..=384 {
        let t = i as f32 / 256.;
        let v = Vec4::value_lerp_hsv(vec(a),vec(b),t);
        let mut out = [0.;4];
        unsafe { native(a.as_ptr(),b.as_ptr(),t,out.as_mut_ptr()); }
        for (x,y) in out.into_iter().zip([v.x,v.y,v.z,v.w]) { assert!((x-y).abs()<1e-6, "{a:?} {b:?} {t}: {x} vs {y}"); }
    }}}
}
'''
    wrapper = '#include "track_color.h"\nvoid native(float*a,float*b,float t,float*out){track_color(a,b,t,out);}'
    engine = (MAP/'customdata.c').read_text()
    start = engine.index('float f2 = f * f, f3 = f2 * f;', engine.index('static bool an_eval('))
    end = engine.index('} else for (int k = 0; k < nd;', start)
    wrapper += '''
float axis(const float *p0, float f) {
    const float *p1=p0+1, *p2=p0+2, *p3=p0+3;
    float out[1]; int nd=1;
''' + engine[start:end] + 'return out[0]; }'
    sp.run(['clang', '-std=c11', '-ffp-contract=off', '-I', MAP, '-x', 'c', '-', '-c', '-o', tmp/'color.o'], input=wrapper, text=True, check=True)
    sp.run(['rustc', '--edition=2021', '-', '-C', 'link-arg='+str(tmp/'color.o'), '-o', tmp/'colors'], input=rust, text=True, check=True)
    sp.run([tmp/'colors'], check=True)
    print('Tracks: 81 colour pairs × 513 interpolation times matched (RGBA, tolerance 1e-6)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mapping', type=Path)
    parser.add_argument('tracks_rs', type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        mapping(args.mapping, Path(folder))
        colors(args.tracks_rs, Path(folder))
