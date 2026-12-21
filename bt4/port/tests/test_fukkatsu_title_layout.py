"""Exercise the title artwork layout without a renderer, window or audio device."""

import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
ARTWORK = ("title", "beerus", "vegeta", "frieza", "goku")


class FukkatsuTitleLayoutTests(unittest.TestCase):
    def test_supported_aspects_preserve_proportions_and_keep_faces_in_view(self):
        compiler = shutil.which("gcc") or shutil.which("cc")
        self.assertIsNotNone(compiler, "C compiler required")
        source = (ROOT / "src/menu/menu_a_c.c").read_text(encoding="utf-8")
        layout = source[source.index("static void Title_EventScene("):
                        source.index("static void Title_EventDraw(")]
        dimensions = []
        for name in ARTWORK:
            path = ROOT / "port/tbo/ui" / f"fukkatsu_{name}.png"
            with path.open("rb") as png:
                header = png.read(26)
            self.assertEqual(header[12:16], b"IHDR")
            dimensions.append(struct.unpack_from(">II", header, 16))
            if name != "title":
                self.assertEqual(header[25], 6, f"{name} needs RGBA")
        sizes = ",".join(f"{{{w},{h}}}" for w, h in dimensions)
        harness = r'''
#include <assert.h>
#include <math.h>
#include <stdint.h>

typedef int32_t s32;
typedef uint16_t u16;
typedef float f32;
#define PS_PLAIN 0
#include "menu/tbo_art.h"
#include "menu/tbo_sizes.h"

typedef struct { f32 x0, y0, x1, y1, u0, v0, u1, v1; } Draw;
static Draw calls[5];
static int count;

static void Ps_SpriteScreen(s32 image, f32 x0, f32 y0, f32 x1, f32 y1,
                            f32 u0, f32 v0, f32 u1, f32 v1, unsigned tint, s32 alpha) {
    assert(count < 5 && image == TBO_FUKKATSU_TITLE + count && alpha == 0x80);
    assert(x0 < x1 && y0 < y1 && 0 <= u0 && u0 < u1 && u1 <= 1 &&
           0 <= v0 && v0 < v1 && v1 <= 1);
    calls[count++] = (Draw){x0, y0, x1, y1, u0, v0, u1, v1};
}
''' + layout + f"\nstatic const unsigned expected[5][2] = {{{sizes}}};\n" + r'''
int main(void) {
    static const f32 aspects[] = {1.333f, 1.600f, 1.778f, 2.389f, 3.556f};
    static const f32 face_x[] = {0, .50f, .53f, .39f, .51f};
    static const f32 face_y[] = {0, .155f, .17f, .48f, .24f};
    for (unsigned n = 0; n < sizeof aspects / sizeof aspects[0]; ++n) {
        f32 aspect = aspects[n];
        count = 0;
        Title_EventScene(aspect);
        assert(count == 5);
        Draw bg = calls[0];
        assert(bg.x0 == 0 && bg.x1 == 512 && bg.y0 == 0 && bg.y1 == 448);
        for (int i = 0; i < count; ++i) {
            int id = TBO_FUKKATSU_TITLE + i;
            assert(sTboSize[id][0] == expected[i][0] && sTboSize[id][1] == expected[i][1]);
            Draw draw = calls[i];
            f32 physical = ((draw.x1 - draw.x0) * aspect / 512) / ((draw.y1 - draw.y0) / 448);
            f32 sampled = (f32)expected[i][0] / expected[i][1] *
                          (draw.u1 - draw.u0) / (draw.v1 - draw.v0);
            assert(fabsf(physical - sampled) < .002f);
            if (i != 0) {
                f32 x = draw.x0 + face_x[i] * (draw.x1 - draw.x0);
                f32 y = draw.y0 + face_y[i] * (draw.y1 - draw.y0);
                assert(x > 22 && x < 490 && y > 28 && y < 320);
            }
        }
        assert(calls[4].y1 - calls[4].y0 > calls[2].y1 - calls[2].y0);
        assert((calls[4].x0 + calls[4].x1) < (calls[2].x0 + calls[2].x1));
    }
}
'''
        with tempfile.TemporaryDirectory(prefix="bt4-title-layout-") as temporary:
            program = Path(temporary) / "layout.c"
            executable = Path(temporary) / ("layout.exe" if os.name == "nt" else "layout")
            program.write_text(harness, encoding="utf-8")
            subprocess.run([compiler, "-std=c99", "-I", str(ROOT / "include"), str(program),
                            "-lm", "-o", str(executable)], check=True, creationflags=NO_WINDOW)
            subprocess.run([str(executable)], check=True, creationflags=NO_WINDOW)
