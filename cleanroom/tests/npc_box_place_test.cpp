// [hud] npc_dialog_box_middle (vr/npc_box_place.h): an NPC's talk box placed in the middle of the view while the stereo view is kept for it
// (martin039383 on 0.228.0, Serg 2026-12-03: the box sat in the upper third of VR F3's view, over the sky).
//
//   npc_box_place_test   exit code 0 = every case passed

#include "../../vr/npc_box_place.h"
#include "../../vr/npc_dialog_view.h"
#include "../../vr/fx_pass_keep.h"   // [hud] npc_dialog_box_depth: the pass that draws the box back is not left out

#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
int g_fails = 0;
int g_checks = 0;
#define CHECK(c)                                               \
	do {                                                       \
		++g_checks;                                            \
		if (!(c)) {                                            \
			++g_fails;                                         \
			std::printf("  FAIL line %d: %s\n", __LINE__, #c); \
		}                                                      \
	} while (0)
}  // namespace

// The game's snapshot (dump_loader/D2R_image.bin, the image as it runs, base 0x140000000), when given: the placement's bytes are kSigPlace,
// each call site is a call, twins call the same function - GetRect 0x8562A0, SetPosition 0x857000, UiScale 0x8460F0 (labels.cpp's).
uint64_t Target(const std::vector<unsigned char>& img, uint64_t site) {
	if (site + 5 > img.size() || img[site] != 0xE8) return 0;
	int32_t rel;
	std::memcpy(&rel, &img[site + 1], 4);
	return site + 5 + static_cast<int64_t>(rel);
}
void Snapshot(const char* path) {
	FILE* f = nullptr;
	if (fopen_s(&f, path, "rb") || !f) { std::printf("  (no snapshot at %s: its cases skipped)\n", path); return; }
	std::vector<unsigned char> img;
	unsigned char buf[1 << 16];
	for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) img.insert(img.end(), buf, buf + n);
	std::fclose(f);
	const uint64_t p = npcbox::kPlaceRva;
	CHECK(img.size() > p + npcbox::kPlaceSize);
	if (img.size() <= p + npcbox::kPlaceSize) return;
	CHECK(std::memcmp(&img[p], npcbox::kSigPlace, sizeof npcbox::kSigPlace) == 0);
	for (uint32_t at : npcbox::kGetRectAt) CHECK(Target(img, p + at) == 0x8562A0);
	for (uint32_t at : npcbox::kSetPosAt) CHECK(Target(img, p + at) == 0x857000);
	for (uint32_t at : npcbox::kUiScaleAt) CHECK(Target(img, p + at) == 0x8460F0);
	CHECK(Target(img, p + npcbox::kRootOffAt) == 0x8462A0);
	CHECK(img[p + npcbox::kPlaceSize - 1] == 0xC3);   // its ret: the function's last byte
	std::printf("  snapshot %s: the placement and its calls checked\n", path);
}

int main(int argc, char** argv) {
	using npcbox::Place;
	if (argc > 1) Snapshot(argv[1]);
	int32_t out[4] = {-1, -1, -1, -1};

	{   // Serg's picture: a square 2043 px eye at the interface scale 1 - the box (140 x 110 units) with its middle in the screen's middle
		const int32_t box[4] = {640, 300, 140, 110};   // where the game put it: the upper third
		CHECK(Place(box, 2043, 2043, 1.0f, 50.0f, 50.0f, out));
		CHECK(out[0] == 2043 / 2 - 70 || out[0] == 2043 / 2 - 70 + 1);
		CHECK(std::abs(out[1] + 55 - 2043 / 2) <= 1);
	}
	{   // Serg 2026-12-04 on 0.228.2 (Akara, VR F3, the view kept; his log 00:01:54): "the game placed it at 1221,407 (191x244, layout
		// units); moved to 985,958 (1920x1920 px, interface scale 0.711, its root at 192,192 px)" - and his screenshot (1919 x 1916) has the
		// box at 236 .. 371 x 478 .. 650 px: left, as high as before ("she moved to the left").
		const float s = 0.711f;
		const int32_t game[4] = {1221, 407, 191, 244};
		CHECK(Place(game, 1920, 1920, s, 50.0f, 50.0f, out, 192, 192));
		CHECK(out[0] == 985 && out[1] == 958);                          // the log's numbers
		CHECK(out[2] == 191 && out[3] == 244);                          // the whole rect: SetPosition copies all four
		const float cx = (out[0] + 0.5f * out[2]) * s + 192.0f, cy = (out[1] + 0.5f * out[3]) * s + 192.0f;
		CHECK(std::fabs(cx - 960.0f) <= 1.0f && std::fabs(cy - 960.0f) <= 1.0f);   // its middle in the picture's middle
		// The game's placement each frame after (0x2BC740 from the update while +0x239): x = her point less half the rect's width,
		// clamped into 0 .. the screen's units less the width; y its own (the box's height not taken off: +0x238 clear), clamped the same.
		const int32_t su = static_cast<int32_t>(1920 / s);              // 2700 units
		auto game_place = [&](const int32_t r[4], int32_t o[4]) {
			const int32_t her = 1221 + 191 / 2;                          // her point across (the first placement: 1221 = point - 95)
			o[0] = std::max(0, std::min(her - r[2] / 2, su - r[2]));
			o[1] = std::max(0, std::min(407, su - r[3]));
			o[2] = r[2]; o[3] = r[3];
		};
		// 0.228.2 handed SetPosition x, y only: its width and height came from the hook's stack beside them (su - 191 and 0)
		const int32_t broken[4] = {985, 958, su - 191, 0};
		int32_t next[4], again[4];
		game_place(broken, next);
		CHECK(next[0] == 62 && next[1] == 407);                         // left, and as high as the game had it
		CHECK(!Place(next, 1920, 1920, s, 50.0f, 50.0f, again, 192, 192));     // height 0: never placed again
		CHECK(std::lround(next[0] * s + 192) == 236);                    // his screenshot's left edge, 236 px
		CHECK(std::abs(static_cast<int32_t>(std::lround(next[1] * s + 192)) - 478) <= 4);   // its top, 478 px (his window 1916 high)
		// fixed: the whole rect - the next frame's game placement and this hook again land it in the middle, the same rect
		game_place(out, next);
		CHECK(next[2] == 191 && next[3] == 244);
		CHECK(Place(next, 1920, 1920, s, 50.0f, 50.0f, again, 192, 192));
		CHECK(again[0] == 985 && again[1] == 958 && again[2] == 191 && again[3] == 244);
		// the two sliders ("two shift sliders, height and width, and I'll set it myself"): his 0.228.2 box had its middle at ~16 % across and
		// ~29 % down his picture - set there, the box's middle lands there; each slider moves it its own way only, live (each placement)
		auto mid = [&](const int32_t r[4], float& px, float& py) {
			px = ((r[0] + 0.5f * r[2]) * s + 192.0f) / 1920.0f * 100.0f;
			py = ((r[1] + 0.5f * r[3]) * s + 192.0f) / 1920.0f * 100.0f;
		};
		float px, py;
		CHECK(Place(game, 1920, 1920, s, 16.0f, 29.0f, again, 192, 192));
		mid(again, px, py);
		CHECK(std::fabs(px - 16.0f) < 0.2f && std::fabs(py - 29.0f) < 0.2f);
		int32_t left[4], low[4];
		CHECK(Place(game, 1920, 1920, s, 30.0f, 50.0f, left, 192, 192) && left[0] < out[0] && left[1] == out[1]);   // across only
		CHECK(Place(game, 1920, 1920, s, 50.0f, 70.0f, low, 192, 192) && low[1] > out[1] && low[0] == out[0]);     // down only
		mid(left, px, py);
		CHECK(std::fabs(px - 30.0f) < 0.2f && std::fabs(py - 50.0f) < 0.2f);
		mid(low, px, py);
		CHECK(std::fabs(px - 50.0f) < 0.2f && std::fabs(py - 70.0f) < 0.2f);
		// the whole screen: 0 / 100 put the box against each edge, never off it (the picture's units from the root: -192/0.711 .. )
		int32_t edge[4];
		CHECK(Place(game, 1920, 1920, s, 0.0f, 0.0f, edge, 192, 192) && edge[0] == 0 && edge[1] == 0);
		const int32_t seen = static_cast<int32_t>((1920 - 192) / s);   // the picture's far edge in the root's units: 2430
		CHECK(Place(game, 1920, 1920, s, 100.0f, 100.0f, edge, 192, 192) && edge[0] == seen - 191 && edge[1] == seen - 244);
		CHECK(std::lround((edge[0] + edge[2]) * s + 192) <= 1920 && std::lround((edge[1] + edge[3]) * s + 192) <= 1920);   // its far edges on it
		// a slider moved while the box is open: the game's next placement over Akara, then this one with the new percent
		game_place(left, next);
		CHECK(Place(next, 1920, 1920, s, 50.0f, 50.0f, again, 192, 192) && again[0] == 985 && again[1] == 958);
	}
	{   // a scale: the screen in layout units (pixels over the scale, truncated as the game's clamp does)
		const int32_t box[4] = {0, 0, 200, 100};
		CHECK(Place(box, 1920, 1080, 0.5f, 50.0f, 50.0f, out));   // 3840 x 2160 units
		CHECK(out[0] == 1920 - 100);
		CHECK(out[1] == 1080 - 50);
		CHECK(Place(box, 1920, 1080, 2.0f, 50.0f, 50.0f, out));   // 960 x 540 units
		CHECK(out[0] == 480 - 100);
		CHECK(out[1] == 270 - 50);
	}
	{   // the interface root's offset (a Safe Screen Percent under 100): a screen point P is (P - off) / scale, as the game's placement makes it
		const int32_t box[4] = {0, 0, 100, 100};
		CHECK(Place(box, 1000, 1000, 1.0f, 50.0f, 50.0f, out, 100, 50));
		CHECK(out[0] == 500 - 100 - 50 && out[1] == 500 - 50 - 50);   // the screen's middle, in the root's units
		CHECK(Place(box, 2000, 2000, 2.0f, 50.0f, 50.0f, out, 200, 200));
		CHECK(out[0] == (1000 - 200) / 2 - 50 && out[1] == (1000 - 200) / 2 - 50);
	}
	{   // the percents: across and down the screen, held to 0 .. 100; not a number: the middle
		const int32_t box[4] = {0, 0, 100, 100};
		CHECK(Place(box, 1000, 1000, 1.0f, 50.0f, 30.0f, out) && out[1] == 300 - 50);
		CHECK(Place(box, 1000, 1000, 1.0f, 50.0f, -5.0f, out) && out[1] == 0);      // 0 at least: the top (the box kept on the screen)
		CHECK(Place(box, 1000, 1000, 1.0f, 50.0f, 130.0f, out) && out[1] == 900);   // 100 at most: the bottom, the box on the screen
		CHECK(Place(box, 1000, 1000, 1.0f, 50.0f, NAN, out) && out[1] == 500 - 50);
		CHECK(Place(box, 1000, 1000, 1.0f, NAN, 50.0f, out) && out[0] == 500 - 50);
		CHECK(npcbox::ClampPct(47.0f) == 47.0f && npcbox::ClampPct(-1.0f) == 0.0f && npcbox::ClampPct(101.0f) == 100.0f);
	}
	{   // kept on the screen as the game's clamp keeps it: a box wider or taller than the screen at its top left
		const int32_t wide[4] = {0, 0, 1500, 100};
		CHECK(Place(wide, 1000, 1000, 1.0f, 50.0f, 50.0f, out) && out[0] == 0);
		const int32_t tall[4] = {0, 0, 100, 900};
		CHECK(Place(tall, 1000, 1000, 1.0f, 50.0f, 80.0f, out) && out[1] == 100);   // 800 - 450 = 350, the most is 1000 - 900
		CHECK(Place(tall, 1000, 1000, 1.0f, 50.0f, 20.0f, out) && out[1] == 0);     // 200 - 450 < 0
	}
	{   // nothing sane: the game's place kept
		const int32_t box[4] = {0, 0, 100, 100}, empty[4] = {10, 10, 0, 0};
		CHECK(!Place(box, 0, 1000, 1.0f, 50.0f, 50.0f, out));
		CHECK(!Place(box, 1000, -5, 1.0f, 50.0f, 50.0f, out));
		CHECK(!Place(box, 1000, 1000, 0.0f, 50.0f, 50.0f, out));
		CHECK(!Place(box, 1000, 1000, NAN, 50.0f, 50.0f, out));
		CHECK(!Place(empty, 1000, 1000, 1.0f, 50.0f, 50.0f, out));
		CHECK(!Place(nullptr, 1000, 1000, 1.0f, 50.0f, 50.0f, out));
		CHECK(!Place(box, 1000, 1000, 1.0f, 50.0f, 50.0f, nullptr));
	}
	{   // the call sites read in the placement: each twin of the other, all inside the function (0x2BC740 .. 0x2BC8A7)
		CHECK(npcbox::kGetRectAt[0] < npcbox::kGetRectAt[1] && npcbox::kSetPosAt[0] < npcbox::kSetPosAt[1]);
		for (uint32_t a : {npcbox::kGetRectAt[1], npcbox::kSetPosAt[1], npcbox::kUiScaleAt[3]})
			CHECK(a + 5 <= npcbox::kPlaceSize);
	}
	{   // when: the stereo view kept for an NPC's talk (vr/npc_dialog_view.h) and the key on - the panel list not asked (the game places
		// the box as it opens, before the list says the talk is the only menu)
		npcview::Where w;
		w.on = true; w.vr = true; w.firstPerson = false; w.nativeView = true; w.inWorld = true; w.talkOnly = false;
		CHECK(npcview::BoxToMiddle(w, true));
		CHECK(!npcview::BoxToMiddle(w, false));   // its own key off: the game's place
		npcview::Where x = w; x.on = false;
		CHECK(!npcview::BoxToMiddle(x, true));    // npc_dialog_keep_view off: the flat picture, the game's place
		x = w; x.firstPerson = true;
		CHECK(!npcview::BoxToMiddle(x, true));    // F4: menu_3d's own way
		x = w; x.nativeView = false;
		CHECK(!npcview::BoxToMiddle(x, true));
		x = w; x.vr = false;
		CHECK(!npcview::BoxToMiddle(x, true));    // the monitor
		x = w; x.inWorld = false;
		CHECK(!npcview::BoxToMiddle(x, true));
	}

	{   // [hud] npc_dialog_box_depth (Serg 2026-12-04 on 0.228.3: "in the middle but too close - push it further, a distance slider")
		CHECK(npcbox::DepthShiftUv(0.0f) == 0.0f);              // the default: nothing cut, as before
		CHECK(npcbox::DepthShiftUv(0.005f) == 0.0f);            // (within 0.01: nothing)
		CHECK(npcbox::DepthShiftUv(-4.0f) < 0.0f);              // - farther
		CHECK(std::fabs(npcbox::DepthShiftUv(2.4f) - 0.012f) < 1e-6f);   // + nearer, in bar_near's units (0.005 uv a step)
		CHECK(npcbox::DepthShiftUv(-50.0f) == npcbox::DepthShiftUv(-10.0f) && npcbox::DepthShiftUv(NAN) == 0.0f);
		// where the cut is: his placed box (985,958 191 x 244 units, scale 0.711, root at 192,192 px of 1920 x 1920) in uv - its middle the
		// picture's middle - and its pixels on the layer, a few px round it
		const int32_t placed[4] = {985, 958, 191, 244};
		float uv[4];
		CHECK(npcbox::BoxUv(placed, 1920, 1920, 0.711f, 192, 192, uv));
		CHECK(std::fabs(0.5f * (uv[0] + uv[2]) - 0.5f) < 0.001f && std::fabs(0.5f * (uv[1] + uv[3]) - 0.5f) < 0.001f);
		CHECK(std::fabs((uv[2] - uv[0]) * 1920.0f - 191 * 0.711f) < 0.5f);
		int32_t px[4];
		CHECK(npcbox::CutRectPx(uv, 1920, 1920, 4, px));
		CHECK(px[0] <= 892 - 4 && px[2] >= 892 + 136 + 4 && px[1] <= 873 - 4 && px[3] >= 873 + 173 + 4);   // the whole box and its edge
		CHECK(px[2] - px[0] < 136 + 12 && px[3] - px[1] < 173 + 12);                                      // and not much more
		CHECK(npcbox::CutRectPx(uv, 960, 960, 4, px) && std::abs((px[0] + px[2]) / 2 - 480) <= 2);          // a layer of another size: the same place
		const float edge[4] = {-0.1f, 0.95f, 0.05f, 1.2f};                                                    // kept in the layer
		CHECK(npcbox::CutRectPx(edge, 1000, 1000, 4, px) && px[0] == 0 && px[3] == 1000);
		const float gone[4] = {1.2f, 0.2f, 1.4f, 0.3f};
		CHECK(!npcbox::CutRectPx(gone, 1000, 1000, 4, px));
		CHECK(!npcbox::BoxUv(placed, 0, 1920, 0.711f, 0, 0, uv));
		const int32_t flat[4] = {985, 958, 2509, 0};   // 0.228.2's broken rect: nothing to cut
		CHECK(!npcbox::BoxUv(flat, 1920, 1920, 0.711f, 192, 192, uv));
	}

	{   // 0.228.4 (Serg: "the talk box just disappears at any value but 0"): the native effects left the pass that draws it back out - with
		// only GameTalkOn on, the interface's pass is drawn (vr/fx_pass_keep.h), in the picture and with the overlays apart
		const char* onNow[4] = {};
		auto keep = [&](const char* entry, std::initializer_list<const char*> on) {
			int k = 0;
			for (const char* u : on) onNow[k++] = u;
			for (; k < 4; ++k) onNow[k] = nullptr;
			return fxpasskeep::Keep(
				entry,
				[&](const char* n, bool* v) {
					*v = false;
					for (const char* u : onNow) if (u && std::strcmp(u, n) == 0) *v = true;
					return true;
				},
				[&](const char*, float* v) { *v = 0.0f; return true; });
		};
		CHECK(keep("F__PS_GameHud", {"GameTalkOn"}) && keep("F__PS_GameHudR", {"GameTalkOn"}));
		CHECK(!keep("F__PS_GameHud", {}) && !keep("F__PS_GameHudR", {}));               // nothing on: left out, as before
		CHECK(keep("F__PS_GameHud", {"GameBarOn"}));                                       // the toolbar's, as before
		CHECK(!keep("F__PS_GameHud", {"GameTalkOn", "OverlaysApart"}));                    // apart: drawn by the overlays' passes ...
		CHECK(keep("F__PS_OvGameHud", {"GameTalkOn"}) && keep("F__PS_OvMadeGameHudR", {"GameTalkOn"}));   // ... which keep it
	}

	std::printf("npc_box_place_test: %s (%d checks, %d failed)\n", g_fails ? "FAILED" : "all passed", g_checks, g_fails);
	return g_fails ? 1 : 0;
}
