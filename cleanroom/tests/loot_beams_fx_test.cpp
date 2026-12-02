// [hud] loot_beams: the effect's own pillars of light (reshade/D2R_DepthFog.fx, the BEAMS marks: BeamsLight) compiled with the system's HLSL compiler
// and run on WARP, without the game and without a headset - the text between the marks is the very shader the game draws. One beam 10 ahead; rays
// through it with the sky behind, with a wall in front of it and a wall behind it, past it, over its top, onto the floor at its foot and away from it.
//
//   loot_beams_fx_test        every check below

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

int g_fails = 0;
void Expect(bool ok, const char* what) {
    if (!ok) ++g_fails;
    printf("%s %s\n", ok ? "  ok  " : "  FAIL", what);
}

constexpr int kRays = 8;
struct alignas(16) Cb {
    float pos[16][4], col[16][4];
    float shape[4], more[4];
    float ro[kRays][4], rd[kRays][4];   // rd.w: the view depth the game drew there
    float back[4];
};
const char* kPrelude =
    "cbuffer C : register(b0) { float4 BeamPos[16]; float4 BeamCol[16]; float4 BeamShape; float4 BeamMore; float4 Ro[8]; float4 Rd[8]; float4 Back; };\n";
const char* kMain =
    "\nvoid VS(uint id : SV_VertexID, out float4 pos : SV_Position) {\n"
    "    const float2 t = float2((id << 1) & 2, id & 2);\n"
    "    pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1);\n"
    "}\n"
    "float4 PS(float4 p : SV_Position) : SV_Target {\n"
    "    const int i = min((int)p.x, 7);\n"
    "    return float4(BeamsLight(Ro[i].xyz, normalize(Rd[i].xyz), Back.xyz, Rd[i].w), 1.0);\n"
    "}\n";

bool Render(ID3D11Device* dev, ID3D11DeviceContext* ctx, ID3D11VertexShader* vs, ID3D11PixelShader* ps, const Cb& cb, std::vector<float>* px) {
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = (sizeof(Cb) + 15) & ~15u;
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA init{&cb, 0, 0};
    ComPtr<ID3D11Buffer> buf;
    if (FAILED(dev->CreateBuffer(&bd, &init, &buf))) return false;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = kRays;
    td.Height = 1;
    td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> rt, stage;
    dev->CreateTexture2D(&td, nullptr, &rt);
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    dev->CreateTexture2D(&td, nullptr, &stage);
    ComPtr<ID3D11RenderTargetView> rtv;
    dev->CreateRenderTargetView(rt.Get(), nullptr, &rtv);
    ID3D11RenderTargetView* rtvs[1] = {rtv.Get()};
    ctx->OMSetRenderTargets(1, rtvs, nullptr);
    const D3D11_VIEWPORT vp{0, 0, (float)kRays, 1, 0, 1};
    ctx->RSSetViewports(1, &vp);
    ctx->VSSetShader(vs, nullptr, 0);
    ctx->PSSetShader(ps, nullptr, 0);
    ID3D11Buffer* cbs[1] = {buf.Get()};
    ctx->PSSetConstantBuffers(0, 1, cbs);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->Draw(3, 0);
    ctx->CopyResource(stage.Get(), rt.Get());
    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(ctx->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &m))) return false;
    px->resize(kRays * 4);
    memcpy(px->data(), m.pData, px->size() * sizeof(float));
    ctx->Unmap(stage.Get(), 0);
    return true;
}

}  // namespace

int main() {
    std::ifstream in(LOOTBEAMS_FX_PATH, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string fx = ss.str();
    const size_t b = fx.find("// BEAMS-BEGIN"), e = fx.find("// BEAMS-END");
    if (b == std::string::npos || e == std::string::npos || e < b) { printf("FAIL: the BEAMS marks are not in the effect\n"); return 1; }
    const size_t bodyAt = fx.find('\n', b) + 1;
    const std::string src = std::string(kPrelude) + fx.substr(bodyAt, e - bodyAt) + kMain;
    ComPtr<ID3DBlob> vsb, psb, errors;
    if (FAILED(D3DCompile(src.data(), src.size(), "beams.hlsl", nullptr, nullptr, "VS", "vs_5_0", 0, 0, &vsb, &errors))) {
        printf("FAIL: vs: %s\n", errors ? (const char*)errors->GetBufferPointer() : "?");
        return 1;
    }
    if (FAILED(D3DCompile(src.data(), src.size(), "beams.hlsl", nullptr, nullptr, "PS", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL1, 0, &psb, &errors))) {
        printf("FAIL: ps: %s\n", errors ? (const char*)errors->GetBufferPointer() : "?");
        return 1;
    }
    printf("the BEAMS block compiles (ps_5_0)\n");
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) {
        printf("FAIL: no WARP device\n");
        return 1;
    }
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &vs);
    dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &ps);

    // The eye 1.7 over the floor (y 0), looking down -z (CamBack +z); one beam, its foot 10 ahead on the floor, gold, full strength; core 0.25,
    // 15 high, the floor glow 1.0, the floor tolerance 0.35.
    Cb cb{};
    cb.pos[0][0] = 0.0f; cb.pos[0][1] = 0.0f; cb.pos[0][2] = -10.0f; cb.pos[0][3] = 1.0f;
    cb.col[0][0] = 0.9f; cb.col[0][1] = 0.75f; cb.col[0][2] = 0.45f; cb.col[0][3] = 0.0f;
    const float shape[4] = {0.25f, 15.0f, 1.0f, 1.0f}, more[4] = {0.35f, 0.0f, 0.0f, 0.0f}, back[4] = {0.0f, 0.0f, 1.0f, 0.0f};
    memcpy(cb.shape, shape, sizeof shape);
    memcpy(cb.more, more, sizeof more);
    memcpy(cb.back, back, sizeof back);
    const float sky = 1e9f;
    struct Ray { float to[3]; float z; };
    const Ray rays[kRays] = {
        {{0.0f, 3.0f, -10.0f}, sky},    // 0: through the beam, 1.3 up it, the sky behind
        {{0.0f, 3.0f, -10.0f}, 5.0f},   // 1: the same with a wall 5 ahead: hidden
        {{3.0f, 3.0f, -10.0f}, sky},    // 2: 3 to the side (12 core radii): nothing
        {{0.5f, 0.0f, -10.0f}, 10.0f},  // 3: onto the floor half a unit from the foot: its glow
        {{5.0f, 0.0f, -10.0f}, 10.0f},  // 4: onto the floor 5 from the foot: nothing
        {{0.0f, 20.0f, -10.0f}, sky},   // 5: over its top: nothing
        {{0.0f, 3.0f, -10.0f}, 12.0f},  // 6: a wall 2 behind the beam: still seen
        {{0.0f, 0.0f, 10.0f}, sky},     // 7: behind the eye: nothing
    };
    for (int i = 0; i < kRays; ++i) {
        cb.ro[i][1] = 1.7f;
        float d[3] = {rays[i].to[0], rays[i].to[1] - 1.7f, rays[i].to[2]};
        const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (int k = 0; k < 3; ++k) cb.rd[i][k] = d[k] / l;
        cb.rd[i][3] = rays[i].z;
    }
    std::vector<float> px;
    if (!Render(dev.Get(), ctx.Get(), vs.Get(), ps.Get(), cb, &px)) { printf("FAIL: no render\n"); return 1; }
    auto r = [&](int i) { return px[i * 4 + 0]; };
    auto bl = [&](int i) { return px[i * 4 + 2]; };
    for (int i = 0; i < kRays; ++i) printf("  ray %d: %.3f %.3f %.3f\n", i, px[i * 4], px[i * 4 + 1], px[i * 4 + 2]);
    Expect(r(0) > 0.5f, "through the beam, the sky behind: bright");
    Expect(r(0) > bl(0), "in its colour (gold: more red than blue)");
    Expect(r(1) < 0.01f, "a wall in front of it: hidden");
    Expect(r(2) < 1e-4f, "well to the side: nothing");
    Expect(r(3) > 0.1f, "the floor at its foot: lit");
    Expect(r(4) < 1e-4f, "the floor far from it: nothing");
    Expect(r(5) < 1e-4f, "over its top: nothing");
    Expect(r(6) > 0.5f * r(0), "a wall behind it: still seen");
    Expect(r(7) < 1e-4f, "behind the eye: nothing");
    cb.pos[0][3] = 0.0f;
    if (!Render(dev.Get(), ctx.Get(), vs.Get(), ps.Get(), cb, &px)) { printf("FAIL: no render\n"); return 1; }
    bool dark = true;
    for (int i = 0; i < kRays; ++i) dark = dark && px[i * 4] == 0.0f && px[i * 4 + 1] == 0.0f && px[i * 4 + 2] == 0.0f;
    Expect(dark, "strength 0: no light at all");
    cb.pos[0][3] = 1.0f;
    cb.shape[3] = 0.0f;
    if (!Render(dev.Get(), ctx.Get(), vs.Get(), ps.Get(), cb, &px)) { printf("FAIL: no render\n"); return 1; }
    dark = true;
    for (int i = 0; i < kRays; ++i) dark = dark && px[i * 4] == 0.0f;
    Expect(dark, "no beams counted: no light");
    if (g_fails) {
        printf("loot_beams_fx_test: %d FAILED\n", g_fails);
        return 1;
    }
    printf("loot_beams_fx_test: all passed\n");
    return 0;
}
