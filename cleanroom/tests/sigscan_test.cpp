// The address resolver (cleanroom/sigscan) on a snapshot of the game's image,
// without the game: the snapshot (tools/dump_d2r.py, dump_loader/D2R_image.bin)
// is put into memory as the image and the loader's API is played by this test.
//
//   sigscan_test <D2R_image.bin>          every case, each in a process of its own
//   sigscan_test <D2R_image.bin> <case>   one case: same, shift, waiting, waitshift, broken, hooked, loaderhook, loaderfirst
//
// same       nothing moved: every address where 3.3.93787 has it, none searched
// shift      every pattern expected 0x10 bytes off: each found by the search, at its own RVA
// waiting    the keyboard move's page does not read at first: it waits, and is found once it reads
// waitshift  the same with the search: not "not found" while a page does not read
// broken     SetBiome's first bytes changed: that one not found, the rest found
// hooked     a function we hooked still checks out against the bytes the hook proved (the engine unit's check after the potion hide's hook)
// loaderhook D2RLoader 1.4's own hook on the UI dispatch: the entry checks out, ours goes on top with the bytes there; a refused hook on
//            top of another's is given up at once; bytes that differ are told apart without asking the loader (its check logs an error each time)
// loaderfirst the same hook in before the first look: the dispatch is still found (its call's target, the jump, the bytes after it)

#include "foreign_hook.h"
#include "game_layout.h"
#include "game_sigs.h"
#include "sigscan.h"

#include <D2RLPlugin/context.h>
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

uintptr_t g_base = 0;
int       g_fails = 0;
int       g_hooks = 0;
uint64_t  g_lastHookRva = 0;
uint8_t   g_lastHookFirst = 0;   // the first expected byte the loader was given
int       g_hookCalls = 0;       // every InstallInlineHook asked for
int       g_checkCalls = 0;      // every CheckExpectedBytes asked for (each mismatch is an error line in the real loader's log)
bool      g_refuseHooks = false; // the loader says no to every hook

#define EXPECT(c, ...)                                         \
	do {                                                       \
		if (!(c)) {                                            \
			++g_fails;                                         \
			std::printf("  FAIL line %d: %s - ", __LINE__, #c); \
			std::printf(__VA_ARGS__);                          \
			std::printf("\n");                                 \
		}                                                      \
	} while (0)

void __cdecl LogInfo(const D2RL::PluginContext*, const char* m) noexcept { std::printf("  [info] %s\n", m); }
void __cdecl LogWarn(const D2RL::PluginContext*, const char* m) noexcept { std::printf("  [warn] %s\n", m); }

bool Same(uint64_t rva, const void* expected, uint32_t n) {
	__try {
		return std::memcmp(reinterpret_cast<const void*>(g_base + rva), expected, n) == 0;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
}

bool __cdecl CheckExpected(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t n) noexcept {
	++g_checkCalls;
	return Same(rva, expected, n);
}

bool __cdecl InstallHook(const D2RL::PluginContext*, const D2RL::InlineHookRegistration* h) noexcept {
	// Not installed: only what the loader would be asked for is checked.
	g_lastHookRva = h->rva;
	g_lastHookFirst = h->expectedSize ? static_cast<const uint8_t*>(h->expected)[0] : 0;
	++g_hookCalls;
	if (g_refuseHooks) return false;
	if (!Same(h->rva, h->expected, h->expectedSize)) return false;
	++g_hooks;
	if (h->original) *h->original = reinterpret_cast<void*>(g_base + h->rva);
	return true;
}

bool __cdecl PatchBytes(const D2RL::PluginContext*, uint64_t rva, const void* expected, uint32_t en, const void* bytes, uint32_t n) noexcept {
	if (!Same(rva, expected, en)) return false;
	DWORD old = 0;
	VirtualProtect(reinterpret_cast<void*>(g_base + rva), n, PAGE_READWRITE, &old);
	std::memcpy(reinterpret_cast<void*>(g_base + rva), bytes, n);
	return true;
}

D2RL::PluginApi     g_api {};
D2RL::PluginContext g_ctx {};

bool Load(const char* path) {
	FILE* f = nullptr;
	if (fopen_s(&f, path, "rb") != 0 || !f) return false;
	std::fseek(f, 0, SEEK_END);
	const long size = std::ftell(f);
	std::fseek(f, 0, SEEK_SET);
	void* mem = VirtualAlloc(nullptr, static_cast<size_t>(size), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	const bool ok = mem && std::fread(mem, 1, static_cast<size_t>(size), f) == static_cast<size_t>(size);
	std::fclose(f);
	g_base = reinterpret_cast<uintptr_t>(mem);
	g_api.apiSize = D2RL::PluginApiSize;
	g_api.logInfo = &LogInfo;
	g_api.logWarn = &LogWarn;
	g_api.logError = &LogWarn;
	g_api.checkExpectedBytes = &CheckExpected;
	g_api.installInlineHook = &InstallHook;
	g_api.patchBytes = &PatchBytes;
	g_ctx.contextSize = D2RL::PluginContextSize;
	g_ctx.api = &g_api;
	g_ctx.exeBase = g_base;
	return ok;
}

void Protect(uint64_t rva, DWORD how) {
	DWORD old = 0;
	VirtualProtect(reinterpret_cast<void*>(g_base + (rva & ~0xFFFull)), 0x1000, how, &old);
}

// Every entry at its own RVA (whatever way it was found).
void ExpectAllAtHome() {
	for (const d2rsig::Sig& s : d2rsig::kSigs) {
		EXPECT(d2rsig::Rva(s.rva) == s.rva, "%s at 0x%llX, wanted 0x%llX", s.name, static_cast<unsigned long long>(d2rsig::Rva(s.rva)),
		       static_cast<unsigned long long>(s.rva));
	}
}

// The expected-byte arrays the code passes keep working, moved or not.
void ExpectLayoutChecks() {
	using namespace d2rcam::layout;
	const Site sites[] = { CamRenderTick, RebuildView, GetProjection, ScreenToRay, ReleaseCamera, GetRenderer, GetGameCamera, GetActiveCamera,
		                   LevelSimTick, FindRooms, EnsureRoomTiled, RoomListPushBack, SetModelRadius, GetModelRadius, ModelRecalcCheck };
	for (const Site& s : sites) {
		EXPECT(d2rsig::Check(s.rva, s.bytes, s.size), "Check 0x%llX", static_cast<unsigned long long>(s.rva));
	}
	// A hook is asked for at the address this build has, with the bytes that are there.
	const int before = g_hooks;
	EXPECT(d2rsig::Hook(RebuildView.rva, RebuildView.bytes, RebuildView.size, nullptr, nullptr), "Hook RebuildView");
	EXPECT(g_hooks == before + 1 && g_lastHookRva == RebuildView.rva, "hook went to 0x%llX", static_cast<unsigned long long>(g_lastHookRva));
	// The background sleep's patch: mov ecx, 10 becomes mov ecx, 0, and the check tells the two apart.
	const uint8_t ten[5] = { 0xB9, 0x0A, 0, 0, 0 }, zero[5] = { 0xB9, 0, 0, 0, 0 };
	EXPECT(d2rsig::Check(0xB6C32, ten, 5) && !d2rsig::Check(0xB6C32, zero, 5), "background sleep before the patch");
	EXPECT(d2rsig::Patch(0xB6C32, ten, 5, zero, 5), "background sleep patch");
	EXPECT(d2rsig::Check(0xB6C32, zero, 5) && !d2rsig::Check(0xB6C32, ten, 5), "background sleep after the patch");
}

void CaseSame() {
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::AllFound(), "%s", d2rsig::Summary().c_str());
	EXPECT(d2rsig::Summary().find("moved") == std::string::npos, "%s", d2rsig::Summary().c_str());
	ExpectAllAtHome();
	ExpectLayoutChecks();
	EXPECT(d2rsig::Rva(0x123456) == 0x123456, "an RVA not in the table comes back as it is");
}

void CaseShift() {
	d2rsig::SetShiftTest(0x10);
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::AllFound(), "%s", d2rsig::Summary().c_str());
	EXPECT(d2rsig::Summary().find("moved") != std::string::npos, "%s", d2rsig::Summary().c_str());
	ExpectAllAtHome();
	ExpectLayoutChecks();
}

constexpr uint64_t kKeyMove = 0x8A960;
constexpr uint64_t kRunLock = 0x2A2375C;   // a data address found through a reference in the same page of code as the keyboard move
constexpr uint64_t kCmdFlags = 0x8AFD0;   // the command flags ([gameplay] move_while_attacking): code in the same page as the keyboard move
constexpr uint64_t kGameMode = 0x8AF90;   // the game's mode (the headset's Players row): a call's target in the same page as the keyboard move

void CaseWaiting() {
	Protect(kKeyMove, PAGE_NOACCESS);
	d2rsig::Resolve(&g_ctx);
	EXPECT(!d2rsig::AllFound(), "%s", d2rsig::Summary().c_str());
	EXPECT(d2rsig::Rva(kKeyMove) == 0, "the keyboard move before its page reads");
	EXPECT(d2rsig::Rva(kRunLock) == 0, "the run flag before the page of the code that names it reads");
	EXPECT(d2rsig::Summary().find("waiting") != std::string::npos && d2rsig::Summary().find("not found") == std::string::npos, "%s",
	       d2rsig::Summary().c_str());
	Protect(kKeyMove, PAGE_EXECUTE_READ);
	Sleep(300);
	EXPECT(d2rsig::Rva(kKeyMove) == kKeyMove, "the keyboard move once its page reads");
	EXPECT(d2rsig::Rva(kRunLock) == kRunLock, "the run flag once its page reads (an entry is looked at again when its address is asked for)");
	EXPECT(d2rsig::Rva(kCmdFlags) == kCmdFlags, "the command flags once their page reads");
	EXPECT(d2rsig::Rva(kGameMode) == kGameMode, "the game's mode once its page reads (found through a call into it: the call's page read, its own not yet)");
	EXPECT(d2rsig::AllFound(), "%s", d2rsig::Summary().c_str());
}

void CaseWaitShift() {
	d2rsig::SetShiftTest(0x10);
	Protect(kKeyMove, PAGE_NOACCESS);
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::Rva(kKeyMove) == 0, "the keyboard move before its page reads");
	EXPECT(d2rsig::Summary().find("waiting") != std::string::npos && d2rsig::Summary().find("not found") == std::string::npos, "%s",
	       d2rsig::Summary().c_str());
	Protect(kKeyMove, PAGE_EXECUTE_READ);
	Sleep(5200);   // the search again: 5 s after the last, more pages read now
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::Rva(kKeyMove) == kKeyMove, "the keyboard move once its page reads");
	EXPECT(d2rsig::AllFound(), "%s", d2rsig::Summary().c_str());
}

void CaseBroken() {
	constexpr uint64_t kSetBiome = 0xE68C20;
	DWORD old = 0;
	VirtualProtect(reinterpret_cast<void*>(g_base + kSetBiome), 8, PAGE_READWRITE, &old);
	std::memset(reinterpret_cast<void*>(g_base + kSetBiome), 0xCC, 8);
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::Rva(kSetBiome) == 0, "SetBiome must not be found");
	const std::string s = d2rsig::Summary();
	EXPECT(s.find("53 of 54") != std::string::npos || s.find("not found: SetBiome") != std::string::npos, "%s", s.c_str());
	for (const d2rsig::Sig& sig : d2rsig::kSigs) {
		if (sig.rva != kSetBiome) EXPECT(d2rsig::Rva(sig.rva) == sig.rva, "%s", sig.name);
	}
}

// A function we hooked is still "the code it was written for" to a check made after the hook: the engine unit asks about the renderer's world-matrix function (0xE3A8C0)
// 7 s after the potion hide has hooked it - the hook's jump is what is there, and the bytes asked about are the ones the hook proved before it patched.
void CaseHooked() {
	constexpr uint64_t kXform = 0xE3A8C0, kInit = 0x771A10;
	static const uint8_t xform[16] = { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56 };
	static const uint8_t init[19] = { 0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0x90, 0xFD, 0xFF, 0xFF };
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::AllFound(), "%s", d2rsig::Summary().c_str());
	EXPECT(d2rsig::Check(kXform, xform, sizeof xform) && d2rsig::Check(kInit, init, sizeof init), "before any hook: both check out");
	void* orig = nullptr;
	EXPECT(d2rsig::Hook(kXform, xform, sizeof xform, reinterpret_cast<void*>(0x1000), &orig), "the hook goes in");
	// what the loader's hook does to the entry: a jump
	DWORD old = 0;
	VirtualProtect(reinterpret_cast<void*>(g_base + kXform), 16, PAGE_READWRITE, &old);
	const uint8_t jmp[16] = { 0xE9, 0x10, 0x20, 0x30, 0x40, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC };
	std::memcpy(reinterpret_cast<void*>(g_base + kXform), jmp, sizeof jmp);
	EXPECT(!Same(kXform, xform, sizeof xform), "the entry is patched now: the loader's own check would fail");
	EXPECT(d2rsig::Check(kXform, xform, sizeof xform), "the check after our hook still says: the code it was written for");
	EXPECT(d2rsig::Check(kXform, xform, 8), "a shorter prefix of the same bytes too");
	uint8_t other[16];
	std::memcpy(other, xform, sizeof other);
	other[5] ^= 0xFF;
	EXPECT(!d2rsig::Check(kXform, other, sizeof other), "other bytes are not the proven ones");
	uint8_t longer[24] = {};
	std::memcpy(longer, xform, sizeof xform);
	EXPECT(!d2rsig::Check(kXform, longer, sizeof longer), "bytes beyond what the hook proved are not vouched for");
	EXPECT(!d2rsig::Hook(kXform, xform, sizeof xform, reinterpret_cast<void*>(0x2000), &orig), "a second hook on the same function is not put on top of the first");
	// a function nobody hooked, patched by someone else: still not the expected code
	EXPECT(d2rsig::Check(kInit, init, sizeof init), "the other function is untouched and checks out");
	VirtualProtect(reinterpret_cast<void*>(g_base + kInit), 16, PAGE_READWRITE, &old);
	std::memset(reinterpret_cast<void*>(g_base + kInit), 0xCC, 8);
	EXPECT(!d2rsig::Check(kInit, init, sizeof init), "a function patched by someone else fails its check as ever");
	EXPECT(!d2rsig::Check(kXform + 0x1000000, xform, sizeof xform), "an RVA that is nowhere near is not vouched for");
}

// D2RLoader 1.4.0-beta (2026-12-02) hooks the UI dispatch after the plugins load: E9 to a relay below the image, the function's own bytes after it.
void CaseLoaderHook() {
	constexpr uint64_t kDispatch = 0x843D90;
	static const uint8_t dispatch[16] = { 0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x89, 0x7C, 0x24, 0x58, 0x4C, 0x8B, 0xF9 };
	constexpr uint64_t kInit = 0x771A10;
	static const uint8_t init[19] = { 0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0x90, 0xFD, 0xFF, 0xFF };
	// the snapshot was taken with our hooks in (their jumps at both entries): the bytes 1.3.1 has there put back first
	auto put = [](uint64_t rva, const uint8_t* b, size_t n) {
		DWORD old = 0;
		VirtualProtect(reinterpret_cast<void*>(g_base + rva), n, PAGE_READWRITE, &old);
		std::memcpy(reinterpret_cast<void*>(g_base + rva), b, n);
	};
	put(kDispatch, dispatch, sizeof dispatch);
	put(kInit, init, sizeof init);
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::Rva(kDispatch) == kDispatch, "the dispatch found: %s", d2rsig::Summary().c_str());
	EXPECT(d2rsig::Check(kDispatch, dispatch, sizeof dispatch), "the dispatch as 1.3.1 has it");
	// the loader's jump: to 0x10000 bytes below the image
	auto jumpOut = [](uint64_t rva) {
		DWORD old = 0;
		VirtualProtect(reinterpret_cast<void*>(g_base + rva), 5, PAGE_READWRITE, &old);
		const int32_t rel = static_cast<int32_t>(-static_cast<int64_t>(rva) - 5 - 0x10000);
		uint8_t* p = reinterpret_cast<uint8_t*>(g_base + rva);
		p[0] = 0xE9;
		std::memcpy(p + 1, &rel, 4);
	};
	jumpOut(kDispatch);
	EXPECT(!Same(kDispatch, dispatch, sizeof dispatch), "the loader's own check would fail now");
	const int checksBefore = g_checkCalls;
	EXPECT(d2rsig::Check(kDispatch, dispatch, sizeof dispatch), "behind the loader's hook it is still the dispatch");
	EXPECT(g_checkCalls == checksBefore, "and the loader was not asked (its check would log an error)");
	void* orig = nullptr;
	EXPECT(d2rsig::Hook(kDispatch, dispatch, sizeof dispatch, reinterpret_cast<void*>(0x1000), &orig), "ours goes on top of the loader's");
	EXPECT(g_lastHookRva == kDispatch && g_lastHookFirst == 0xE9, "asked at 0x%llX with the bytes there (first 0x%02X)",
	       static_cast<unsigned long long>(g_lastHookRva), g_lastHookFirst);
	EXPECT(d2rsig::Check(kDispatch, dispatch, sizeof dispatch), "after ours: the bytes our hook proved");
	EXPECT(!d2rsig::HookGivenUp(kDispatch), "not given up");

	// the same, with a loader that refuses a hook on top of its own (MH_ERROR_ALREADY_CREATED): one ask, then given up - and no more asks
	EXPECT(d2rsig::Check(kInit, init, sizeof init), "the other function as 1.3.1 has it");
	jumpOut(kInit);
	g_refuseHooks = true;
	const int asksBefore = g_hookCalls;
	for (int k = 0; k < 10; ++k) d2rsig::Hook(kInit, init, sizeof init, reinterpret_cast<void*>(0x2000), &orig);
	EXPECT(g_hookCalls - asksBefore == d2rsig::foreign::kHookTriesOverForeign, "asked %d times", g_hookCalls - asksBefore);
	EXPECT(d2rsig::HookGivenUp(kInit), "given up after %d", d2rsig::foreign::kHookTriesOverForeign);
	g_refuseHooks = false;

	// other code where a function was expected: no, and the loader is never asked - however often it is looked at
	constexpr uint64_t kSetBiome = 0xE68C20;
	static uint8_t biome[8];
	std::memcpy(biome, reinterpret_cast<const void*>(g_base + kSetBiome), sizeof biome);
	DWORD old = 0;
	VirtualProtect(reinterpret_cast<void*>(g_base + kSetBiome), 8, PAGE_READWRITE, &old);
	std::memset(reinterpret_cast<void*>(g_base + kSetBiome), 0xCC, 8);
	const int checks2 = g_checkCalls, asks2 = g_hookCalls;
	for (int k = 0; k < 20; ++k) {
		EXPECT(!d2rsig::Check(kSetBiome, biome, sizeof biome), "other code is not the function");
		d2rsig::Hook(kSetBiome, biome, sizeof biome, reinterpret_cast<void*>(0x3000), &orig);
	}
	EXPECT(g_checkCalls == checks2, "the loader's check asked %d times", g_checkCalls - checks2);
	EXPECT(g_hookCalls == asks2, "the loader's hook asked %d times", g_hookCalls - asks2);
	// a byte patch is never put over another's jump
	EXPECT(!d2rsig::Patch(kDispatch, dispatch, 5, dispatch, 5), "no patch over a hook");
	// a short check of the jump alone proves nothing
	EXPECT(!d2rsig::Check(kInit, init, 5), "five bytes are the jump itself");
}

void CaseLoaderFirst() {
	constexpr uint64_t kDispatch = 0x843D90;
	static const uint8_t dispatch[16] = { 0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x89, 0x7C, 0x24, 0x58, 0x4C, 0x8B, 0xF9 };
	DWORD old = 0;
	VirtualProtect(reinterpret_cast<void*>(g_base + kDispatch), 16, PAGE_READWRITE, &old);
	uint8_t* p = reinterpret_cast<uint8_t*>(g_base + kDispatch);
	std::memcpy(p, dispatch, sizeof dispatch);
	const int32_t rel = static_cast<int32_t>(-static_cast<int64_t>(kDispatch) - 5 - 0x10000);
	p[0] = 0xE9;
	std::memcpy(p + 1, &rel, 4);
	d2rsig::Resolve(&g_ctx);
	EXPECT(d2rsig::Rva(kDispatch) == kDispatch, "the dispatch found behind the loader's hook: %s", d2rsig::Summary().c_str());
	EXPECT(d2rsig::Check(kDispatch, dispatch, sizeof dispatch), "and it checks out");
	// a jump inside the image there is the game's own code: not the dispatch
	const int32_t inImage = 0x100;
	std::memcpy(p + 1, &inImage, 4);
	EXPECT(!d2rsig::Check(kDispatch, dispatch, sizeof dispatch), "a jump within the game is other code");
}

}   // namespace

int main(int argc, char** argv) {
	if (argc < 2) {
		std::printf("sigscan_test <D2R_image.bin> [case]\n");
		return 2;
	}
	if (argc == 2) {   // every case in a process of its own (the resolver keeps its state)
		int bad = 0;
		for (const char* c : { "same", "shift", "waiting", "waitshift", "broken", "hooked", "loaderhook", "loaderfirst" }) {
			char exe[MAX_PATH];
			GetModuleFileNameA(nullptr, exe, MAX_PATH);
			std::string cmd = std::string("\"") + exe + "\" \"" + argv[1] + "\" " + c;
			STARTUPINFOA si { sizeof(si) };
			PROCESS_INFORMATION pi {};
			if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return 2;
			WaitForSingleObject(pi.hProcess, INFINITE);
			DWORD code = 1;
			GetExitCodeProcess(pi.hProcess, &code);
			CloseHandle(pi.hProcess);
			CloseHandle(pi.hThread);
			bad += code != 0;
		}
		std::printf(bad ? "%d case(s) FAILED\n" : "all cases passed\n", bad);
		return bad ? 1 : 0;
	}
	if (!Load(argv[1])) {
		std::printf("cannot read %s\n", argv[1]);
		return 2;
	}
	const std::string c = argv[2];
	std::printf("== %s\n", c.c_str());
	if (c == "same") CaseSame();
	else if (c == "shift") CaseShift();
	else if (c == "waiting") CaseWaiting();
	else if (c == "waitshift") CaseWaitShift();
	else if (c == "broken") CaseBroken();
	else if (c == "hooked") CaseHooked();
	else if (c == "loaderhook") CaseLoaderHook();
	else if (c == "loaderfirst") CaseLoaderFirst();
	else return 2;
	std::printf(g_fails ? "== %s: %d FAILED\n" : "== %s: ok\n", c.c_str(), g_fails);
	return g_fails ? 1 : 0;
}
