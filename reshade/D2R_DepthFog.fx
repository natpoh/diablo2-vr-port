// D2R_DepthFog - distance fog and a sky for Diablo II: Resurrected under the
// vrcam plugin.
//
// Fog hides the edge where the loaded rooms end, so the render distance can
// stay modest. vrcam draws with an infinite reverse-Z projection, so the raw
// depth is d = near / z: distance = NearPlane / d, in the game's world units
// (the hero is about 7.5 tall).
//
// The sky fills the black void beyond the world: pixels with no depth at all
// that are (nearly) black. Its colour depends only on the direction the pixel
// looks in, so in stereo it sits exactly at infinity. vrcam hands over the
// camera's axes and projection per eye, and the palette of the area's biome;
// it switches the sky off underground, in caves and while a panel is open.
// With the sky on, the fog fades into the sky's horizon instead of FogColor.
//
// vrcam joins ReShade as an add-on and sets every uniform each frame from
// d2r_vr.ini [fog] and [sky] - the settings window's sliders. It also switches
// the technique on and off. Values typed into ReShade's own UI are overwritten
// while vrcam is running.
//
// Self-contained on purpose: FlatVR's ReShade install skips the effect
// packages, so ReShade.fxh is usually not there.
//
// The HUD is drawn over the same depth, so HUD pieces sitting over far scenery
// get fogged too. Bottom-corner orbs sit over the near ground and stay clear.
// Over the sky, only dark HUD pixels are at risk: bright ones are left alone.

uniform float NearPlane <
    hidden = true;
> = 1.5;

uniform bool FogOn <
    hidden = true;
> = true;

uniform float FogStart <
    ui_type = "slider"; ui_min = 0.0; ui_max = 2000.0; ui_step = 1.0;
    ui_label = "Fog start"; ui_tooltip = "World distance where the fog begins (set by vrcam).";
> = 150.0;

uniform float FogEnd <
    ui_type = "slider"; ui_min = 1.0; ui_max = 4000.0; ui_step = 1.0;
    ui_label = "Fog end"; ui_tooltip = "World distance where the fog is complete (set by vrcam).";
> = 600.0;

uniform float FogCurve <
    ui_type = "slider"; ui_min = 0.3; ui_max = 4.0; ui_step = 0.05;
    ui_label = "Fog curve"; ui_tooltip = "1 = linear, above 1 keeps the middle distance clearer.";
> = 1.6;

uniform float FogBlur <
    ui_type = "slider"; ui_min = 0.0; ui_max = 12.0;
    ui_label = "Fog depth blur (px)";
    ui_tooltip = "The fog is averaged over a 3x3 grid this many pixels apart: single holes and specks in the depth melt away. 0 = per pixel.";
> = 3.0;

uniform float3 FogColor <
    ui_type = "color"; ui_label = "Fog colour"; ui_tooltip = "Set by vrcam per act ([fog] color_*); without one the sky's horizon is used.";
> = float3(0.02, 0.02, 0.025);

uniform bool FogFixed < hidden = true; > = false;   // vrcam: the act has its own fog colour, the sky does not tint it
// vrcam: the game draws the fog ([fog] game_fog) and this effect the sky - the sky's low part sinks into FogColor as with our own fog on
uniform bool SkyFogHorizon < hidden = true; > = false;
// vrcam [fog] light: the fog for weak graphics cards - the scene's depth read once a pixel, the fog by it, the sky in the void; none of the
// rest (no neighbours, no blur, no fog over what is drawn on the void, no interface mask, no cave ceiling). Without ReShade the plugin also
// leaves out the passes only the rest needs.
uniform bool FogLight < hidden = true; > = false;
// vrcam: how much of each act's night picture shows, 0 by day .. 1 at full
// night - the game's own light (D2R_SkyNight_<act>.png, tools/gen_night_sky.py).
uniform float SkyNightMix < hidden = true; > = 0.0;
// vrcam, [sky] drift: the painted sky turns slowly round the viewer (1) or stands still (0).
// Off by default: the stars painted into a night picture went round with its clouds.
uniform float SkyDrift < hidden = true; > = 0.0;

uniform bool UpsideDown <
    ui_label = "Depth upside down"; ui_tooltip = "Tick if the fog sits on the wrong half of the picture.";
> = false;

uniform bool ShowDistance <
    ui_label = "Show distance (tuning)"; ui_tooltip = "Grey ramp of the fog amount instead of the picture.";
> = false;
uniform float CeilFineDetail <
    ui_type = "slider"; ui_min = 0.0; ui_max = 2.0; ui_step = 0.05;
    ui_label = "Ceiling fine detail";
    ui_tooltip = "A finer layer of the ceiling's own stone picture over it, near the eye - 0 = none.";
> = 0.7;
uniform bool ShowCeilingCut <
    ui_label = "Show ceiling cut (tuning)";
    ui_tooltip = "Under a cave ceiling: what the game drew, by its height over the hero's floor -\n"
                 "blue low to green at the ceiling, red above it (cut), a white line every 5 units.";
> = false;

// Sky, all set by vrcam.
//
// Both eyes' values, each present: which eye a frame is for comes from the
// technique (D2R_DepthFog = left, D2R_DepthFog_R = right), never from a
// uniform. Under D3D12 ReShade keeps one constant buffer per effect and
// rewrites it in place at every present; with a pair drawn per game frame the
// right eye's present wrote it before the GPU had run the left eye's effect,
// and the left eye drew the right eye's sky.
uniform bool SkyOn < hidden = true; > = false;
// vrcam [sky] game_sky: the game draws our sky itself (a dome round the eye) - its pixels, at or beyond SkyDomeDepth (reversed Z: depth
// at or under it; the void too), are left as the game drew them: no sky of ours over them, no fog. The game's depth is 24-bit (D24S8):
// the dome stands ~32 of its steps above the far plane (~26000 units at a near plane of 0.05), nearer than any fog's reach - at 10^7
// units it rounded to the far plane and was never drawn (PC1, 2026-10-27). False (the default, and all vrcam sends without the dome): as
// before.
uniform bool SkyByGame < hidden = true; > = false;
uniform float SkyDomeDepth < hidden = true; > = 1e-6;
// vrcam [sky] dome_fog_horizon (Serg, the game's dome against our old sky: "у нового резкая граница", "и цвет не совпадает"): the dome's
// low part sinks into the act's fog colour as our own sky's did (SkyFogHorizon), so the fogged land meets the dome without an edge.
// Sent true only while the dome is shown and a fog is drawn (ours or the game's with our numbers). False: the dome as the game drew it.
uniform bool DomeFogHorizon < hidden = true; > = false;
uniform bool ArcaneSkyOn < hidden = true; > = false;
uniform bool ArcaneFogIntoSky < hidden = true; > = true;   // [fog] arcane_into_sky: its fog the sky behind each point (off: FogColor, its own)   // [sky] arcane_sky: in the Arcane Sanctuary the game's own star layers all round
// [sky] cover_rims: the sky goes over the dark rim the game leaves round anything against the void (DepthFogWorld; VR F4)
uniform bool SkyOverRims < hidden = true; > = false;

// The Arcane Sanctuary's sky - after bearstonem/d2r-pcvr (MIT), v0.3.18. Its
// pictures are made on the player's machine from that player's own game (D2R_VR_Settings,
// "prepare assets": the game's t_fx_stars_far/mid/near as R/G/B and its
// t_fx_cloud_noise_03), never shipped. vrcam sets D2R_ARCANE_SKY 1 once both
// files are there: a texture source not found fails ReShade's reload.
#ifndef D2R_ARCANE_SKY
 #define D2R_ARCANE_SKY 0
#endif
#if D2R_ARCANE_SKY
texture2D ArcaneStarsTex < source = "D2R_Arcane/stars.png"; > { Width = 1024; Height = 512; Format = RGBA8; };
sampler2D ArcaneStarsSmp { Texture = ArcaneStarsTex; AddressU = WRAP; AddressV = WRAP; };
texture2D ArcaneCloudsTex < source = "D2R_Arcane/clouds.png"; > { Width = 512; Height = 512; Format = RGBA8; };
sampler2D ArcaneCloudsSmp { Texture = ArcaneCloudsTex; AddressU = WRAP; AddressV = WRAP; };

// Sampled by the world direction on three planes (triplanar): all six directions,
// below the floating platforms too, no card edge, no seam, no pole. Only the
// direction counts, so the head's movement brings no star nearer.
// ARCANE-BEGIN (cleanroom/tests/arcane_sky_test.cpp compiles the text between these marks and runs it on WARP against a C++ mirror)
float3 ArcaneStars(float3 p, float3 weights)
{
    return tex2Dlod(ArcaneStarsSmp, float4(p.yz, 0, 0)).rgb * weights.x
         + tex2Dlod(ArcaneStarsSmp, float4(p.zx, 0, 0)).rgb * weights.y
         + tex2Dlod(ArcaneStarsSmp, float4(p.xy, 0, 0)).rgb * weights.z;
}
float ArcaneClouds(float3 p, float3 weights)
{
    return tex2Dlod(ArcaneCloudsSmp, float4(p.yz, 0, 0)).r * weights.x
         + tex2Dlod(ArcaneCloudsSmp, float4(p.zx, 0, 0)).r * weights.y
         + tex2Dlod(ArcaneCloudsSmp, float4(p.xy, 0, 0)).r * weights.z;
}
float3 ArcaneSky(float3 dir)
{
    float3 weights = pow(abs(dir), 8.0);
    weights /= max(dot(weights, float3(1, 1, 1)), 0.0001);
    const float3 maps = ArcaneStars(dir * 1.8 + float3(0.13, 0.37, 0.61), weights);
    const float stars = dot(maps, float3(0.38, 0.55, 0.8));
    const float broad = ArcaneClouds(dir * 0.7 + float3(0.1, 0.3, 0.7), weights);
    const float detail = ArcaneClouds(dir * 2.4 + float3(0.6, 0.8, 0.2), weights);
    const float density = smoothstep(0.18, 0.78, broad) * (0.25 + 0.75 * detail);
    const float tint = smoothstep(-0.8, 0.8, dot(dir, normalize(float3(0.6, 0.2, -0.7))));
    const float3 nebula = lerp(float3(0.025, 0.05, 0.17), float3(0.015, 0.14, 0.11), tint);
    return float3(0.001, 0.002, 0.006) + nebula * density + stars * float3(0.8, 0.9, 1.0);
}
// ARCANE-END
// [sky] arcane_fog: the fog's colour under that sky - the sky behind the point without its stars (the dark and the
// nebula only), so a far platform dissolves into the void round it, not into a speckle of stars
float3 ArcaneHaze(float3 dir)
{
    float3 weights = pow(abs(dir), 8.0);
    weights /= max(dot(weights, float3(1, 1, 1)), 0.0001);
    const float broad = ArcaneClouds(dir * 0.7 + float3(0.1, 0.3, 0.7), weights);
    const float detail = ArcaneClouds(dir * 2.4 + float3(0.6, 0.8, 0.2), weights);
    const float density = smoothstep(0.18, 0.78, broad) * (0.25 + 0.75 * detail);
    const float tint = smoothstep(-0.8, 0.8, dot(dir, normalize(float3(0.6, 0.2, -0.7))));
    const float3 nebula = lerp(float3(0.025, 0.05, 0.17), float3(0.015, 0.14, 0.11), tint);
    return float3(0.001, 0.002, 0.006) + nebula * density;
}
#endif
// The camera's axes in the world (y up); it looks along -CamBack. 0 = left eye, 1 = right.
uniform float3 CamRight0 < hidden = true; > = float3(1.0, 0.0, 0.0);
uniform float3 CamUp0 < hidden = true; > = float3(0.0, 1.0, 0.0);
uniform float3 CamBack0 < hidden = true; > = float3(0.0, 0.0, 1.0);
uniform float3 CamRight1 < hidden = true; > = float3(1.0, 0.0, 0.0);
uniform float3 CamUp1 < hidden = true; > = float3(0.0, 1.0, 0.0);
uniform float3 CamBack1 < hidden = true; > = float3(0.0, 0.0, 1.0);
// Each eye's projection: M[0], M[5], M[8], M[9].
uniform float4 SkyProj0 < hidden = true; > = float4(0.5625, 1.0, 0.0, 0.0);
uniform float4 SkyProj1 < hidden = true; > = float4(0.5625, 1.0, 0.0, 0.0);
uniform float3 SkyZenith < hidden = true; > = float3(0.10, 0.13, 0.18);
uniform float3 SkyHorizon < hidden = true; > = float3(0.35, 0.30, 0.28);
uniform float3 SunDir < hidden = true; > = float3(0.0, 0.2, 1.0);
uniform float SkySun < hidden = true; > = 0.5;          // 0 = no sun
uniform float SkyClouds < hidden = true; > = 0.7;       // cover 0..1
uniform float SkyStars < hidden = true; > = 0.0;
uniform float SkyBrightness < hidden = true; > = 1.0;
uniform float SkySaturation < hidden = true; > = 1.0;   // [frontend] (Unleashed PR #583, MPL 2.0): the painted sky's colour kept (0 = grey)
uniform float SkyTex < hidden = true; > = 0.0;        // 0 = drawn here, 1..6 = painted: act 1-5, act 5 snow
uniform bool SkyCapOn < hidden = true; > = true;       // the painted sky has its zenith picture
uniform float Timer < source = "timer"; >;

// The cave ceiling (docs/plan_cave_ceiling.md), set by vrcam ([ceiling]) in the
// biomes on its list, from inside only: in the void, where the sky is outdoors,
// each eye's ray meets a plane CeilHeight over the hero's floor - so it stands
// at its true depth in stereo. Uses the sky's per-eye axes and projection.
// First step, the test: a grey plane with a grid (stereo and height in the headset).
uniform bool CeilOn < hidden = true; > = false;
uniform float CeilHeight < hidden = true; > = 30.0;     // over the hero's floor, world units
uniform float CeilScale < hidden = true; > = 10.0;      // world units per tile (the grid's cell)
uniform float CeilBrightness < hidden = true; > = 1.0;
uniform float3 CeilEye0 < hidden = true; > = float3(0.0, 7.0, 0.0);   // each eye less the hero (his feet)
uniform float3 CeilEye1 < hidden = true; > = float3(0.0, 7.0, 0.0);
uniform float2 CeilHero0 < hidden = true; > = float2(0.0, 0.0);       // the hero's x, z wrapped on 64 tiles
uniform float2 CeilHero1 < hidden = true; > = float2(0.0, 0.0);

// The HUD nearer in AFR stereo (vrcam [stereo] ui_near). The game draws its
// HUD without a camera of its own, so it is found in the picture: in the left
// and the right eye's frames it sits on the same pixels, while the world moves
// by the eyes' parallax. Pixels equal to the previous frame (the other eye)
// in the lower part of the screen are taken for the HUD and moved apart per
// eye. Flat areas of the ground that match too move along - unseen, being flat.
uniform float HudShift < hidden = true; > = 0.0;   // uv: the left eye's HUD moves this much right, the right eye's left
uniform float HudTop < hidden = true; > = 0.70;    // the HUD is looked for below this height (uv)
// vrcam: presents alternate the eyes (VR stereo) - only then is "the same in both eyes" the interface; in flat the still world below HudTop
// was taken for it and the sky stopped at that row (vr/sky_paths.h, 2026-10-29)
uniform bool HudByEyes < hidden = true; > = false;
uniform float HudTol < hidden = true; > = 0.02;    // colour difference still counted as "the same"
texture2D HudCurTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
texture2D HudPrevTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
sampler2D HudCurSmp { Texture = HudCurTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D HudPrevSmp { Texture = HudPrevTex; MinFilter = POINT; MagFilter = POINT; };
// Where the HUD was found, held for a few frames: an animated orb or a pixel
// the eyes happen to differ on left the HUD for one frame and it flickered.
texture2D HudMaskTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = R8; };
texture2D HudMaskOldTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = R8; };
sampler2D HudMaskSmp { Texture = HudMaskTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D HudMaskOldSmp { Texture = HudMaskOldTex; MinFilter = POINT; MagFilter = POINT; };

// Painted skies (tools/gen_sky.py, or any picture), one pair per act. vrcam sets
// the file names as preprocessor definitions from d2r_vr.ini [sky] texture_* /
// cap_* (bare names are looked for in reshade-shaders\Textures); a slot with no
// picture keeps the act 1 files here and is never sampled. Pictures of another
// size are scaled to the declared one.
// The band goes round the viewer, wrapped twice round the circle: its bottom
// edge 8 degrees under the horizon, its top 65 degrees up. Above 40 degrees it
// hands over to the cap, a square picture of the clouds seen straight up, laid
// flat over the viewer (a band's top rows would only pinch into a point there).
#ifndef D2R_SKY_ACT1
 #define D2R_SKY_ACT1 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT1
 #define D2R_SKYCAP_ACT1 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT2
 #define D2R_SKY_ACT2 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT2
 #define D2R_SKYCAP_ACT2 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT3
 #define D2R_SKY_ACT3 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT3
 #define D2R_SKYCAP_ACT3 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT4
 #define D2R_SKY_ACT4 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT4
 #define D2R_SKYCAP_ACT4 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_ACT5
 #define D2R_SKY_ACT5 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_ACT5
 #define D2R_SKYCAP_ACT5 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKY_SNOW
 #define D2R_SKY_SNOW "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAP_SNOW
 #define D2R_SKYCAP_SNOW "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif

// Each act's night picture, blended in by SkyNightMix; an act without one keeps
// the act 1 day file here and is never sampled.
#ifndef D2R_SKYN_ACT1
 #define D2R_SKYN_ACT1 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT1
 #define D2R_SKYCAPN_ACT1 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT2
 #define D2R_SKYN_ACT2 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT2
 #define D2R_SKYCAPN_ACT2 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT3
 #define D2R_SKYN_ACT3 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT3
 #define D2R_SKYCAPN_ACT3 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT4
 #define D2R_SKYN_ACT4 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT4
 #define D2R_SKYCAPN_ACT4 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_ACT5
 #define D2R_SKYN_ACT5 "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_ACT5
 #define D2R_SKYCAPN_ACT5 "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
#ifndef D2R_SKYN_SNOW
 #define D2R_SKYN_SNOW "D2R_Sky_ours/D2R_Sky_act1.png"
#endif
#ifndef D2R_SKYCAPN_SNOW
 #define D2R_SKYCAPN_SNOW "D2R_Sky_ours/D2R_SkyCap_act1.png"
#endif
texture2D SkyNBand1Tex < source = D2R_SKYN_ACT1; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand1Smp { Texture = SkyNBand1Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap1Tex < source = D2R_SKYCAPN_ACT1; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap1Smp { Texture = SkyNCap1Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand2Tex < source = D2R_SKYN_ACT2; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand2Smp { Texture = SkyNBand2Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap2Tex < source = D2R_SKYCAPN_ACT2; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap2Smp { Texture = SkyNCap2Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand3Tex < source = D2R_SKYN_ACT3; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand3Smp { Texture = SkyNBand3Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap3Tex < source = D2R_SKYCAPN_ACT3; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap3Smp { Texture = SkyNCap3Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand4Tex < source = D2R_SKYN_ACT4; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand4Smp { Texture = SkyNBand4Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap4Tex < source = D2R_SKYCAPN_ACT4; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap4Smp { Texture = SkyNCap4Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand5Tex < source = D2R_SKYN_ACT5; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand5Smp { Texture = SkyNBand5Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap5Tex < source = D2R_SKYCAPN_ACT5; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap5Smp { Texture = SkyNCap5Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyNBand6Tex < source = D2R_SKYN_SNOW; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyNBand6Smp { Texture = SkyNBand6Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyNCap6Tex < source = D2R_SKYCAPN_SNOW; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyNCap6Smp { Texture = SkyNCap6Tex; AddressU = WRAP; AddressV = WRAP; };

texture2D SkyBand1Tex < source = D2R_SKY_ACT1; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyBand1Smp { Texture = SkyBand1Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap1Tex < source = D2R_SKYCAP_ACT1; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap1Smp { Texture = SkyCap1Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand2Tex < source = D2R_SKY_ACT2; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyBand2Smp { Texture = SkyBand2Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap2Tex < source = D2R_SKYCAP_ACT2; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap2Smp { Texture = SkyCap2Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand3Tex < source = D2R_SKY_ACT3; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyBand3Smp { Texture = SkyBand3Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap3Tex < source = D2R_SKYCAP_ACT3; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap3Smp { Texture = SkyCap3Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand4Tex < source = D2R_SKY_ACT4; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyBand4Smp { Texture = SkyBand4Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap4Tex < source = D2R_SKYCAP_ACT4; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap4Smp { Texture = SkyCap4Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand5Tex < source = D2R_SKY_ACT5; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyBand5Smp { Texture = SkyBand5Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap5Tex < source = D2R_SKYCAP_ACT5; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap5Smp { Texture = SkyCap5Tex; AddressU = WRAP; AddressV = WRAP; };
texture2D SkyBand6Tex < source = D2R_SKY_SNOW; > { Width = 1536; Height = 1024; Format = RGBA8; };
sampler2D SkyBand6Smp { Texture = SkyBand6Tex; AddressU = WRAP; AddressV = CLAMP; };
texture2D SkyCap6Tex < source = D2R_SKYCAP_SNOW; > { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D SkyCap6Smp { Texture = SkyCap6Tex; AddressU = WRAP; AddressV = WRAP; };

texture2D FogColorTex : COLOR;
// The scene's depth. In VR with D2R VR Settings' square window: vrcam's own pick (D2RVR_DEPTH) - for a
// square window ReShade's Generic Depth may take the game's shadow map, square too. Everywhere else
// ReShade's DEPTH as before 0.161: flat mode with the game's Resolution Scale above 100 had no depth of
// vrcam's at all - no sky, no fog (2026-10-12). vrcam says which (OwnDepth).
texture2D FogDepthTex : D2RVR_DEPTH;
texture2D FogDepthRsTex : DEPTH;
sampler2D FogColorSmp { Texture = FogColorTex; };
sampler2D FogDepthSmp { Texture = FogDepthTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D FogDepthRsSmp { Texture = FogDepthRsTex; MinFilter = POINT; MagFilter = POINT; };
uniform bool OwnDepth < hidden = true; > = false;
// vrcam's eyes by turns with the other eye made on the GPU: the overlays apart (see D2R_Overlay at the end)
uniform bool OverlaysApart < hidden = true; > = false;
// The eye made's overlays (D2R_OverlayMade / _R) hidden by D2RVR_DEPTH_MADE, its own depth moved with its picture (vrcam [stereo]
// turn_overlay_depth, off by default); false: by nothing. Which eye is the made one is the technique's, never a uniform: see Phantom.
uniform bool OverlayMadeOn < hidden = true; > = false;
texture2D OverlayMadeDepthTex : D2RVR_DEPTH_MADE;          // vrcam's: R32_FLOAT, reverse-Z near / distance like the game's, the picture's own size
sampler2D OverlayMadeDepthSmp { Texture = OverlayMadeDepthTex; MinFilter = POINT; MagFilter = POINT; };

// [fog] spare_effects (vrcam, vr/fog_spare.h): the game's own transparent targets of this frame, copied at its
// transparent resolve - the weighted-blended accumulation and revealage, the additive target, and the resolve's
// result. Read at the game's render size as the depth is (DepthScale). SpareOn only while this frame's copies are there.
uniform bool SpareOn < hidden = true; > = false;
texture2D SpareAccumTex : D2RVR_SPARE_ACCUM;
texture2D SpareRevealTex : D2RVR_SPARE_REVEAL;
texture2D SpareGlowTex : D2RVR_SPARE_GLOW;
texture2D SpareResolvedTex : D2RVR_SPARE_RESOLVED;
sampler2D SpareAccumSmp { Texture = SpareAccumTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D SpareRevealSmp { Texture = SpareRevealTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D SpareGlowSmp { Texture = SpareGlowTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D SpareResolvedSmp { Texture = SpareResolvedTex; MinFilter = POINT; MagFilter = POINT; };
// FOGSPARE-BEGIN (cleanroom/tests/fog_spare_test.cpp compiles the text between these marks and runs it on WARP against vr/fog_spare_math.h)
// How much of a pixel is the game's opaque scene, 0..1, from its ps_transparent_resolve's own sums:
// R = a * S + (1 - a) * T + A, T = accum.rgb / accum.a * reveal.yzw, a = reveal.x - what the effects add is
// E = (1 - a) * T + A, and the opaque share (R - E) / R by luminance. Only that much is fogged: a flame or a
// spell in front of a far wall is not fogged as the wall.
float OpaqueShare(float3 r, float4 accum, float4 reveal, float3 glow)
{
    float3 e = glow;
    if (accum.w > 0.0) e += (1.0 - saturate(reveal.x)) / accum.w * accum.rgb * reveal.yzw;
    const float3 lum = float3(0.2126, 0.7152, 0.0722);
    const float lr = dot(max(r, 0.0), lum), le = dot(max(e, 0.0), lum);
    return lr > 1e-6 ? saturate(1.0 - le / lr) : 1.0;
}
// FOGSPARE-END
// [render] fog_in_frame (vrcam, vr/fog_in_frame.h): the scene's fog is drawn inside the game's own frame, before its
// fire, spells and smoke, which the game then lays over the fogged scene. Here a drawn pixel keeps it; the void (the
// sky, the ceiling, the fog of the black beyond the world) stays ours. On only while the frame's fog is drawn.
uniform bool FogInFrame < hidden = true; > = false;
// [debug] fog_in_frame_paint (vrcam): 1 = what this pass does where the frame leaves a pixel to it, painted - a rim (no depth
// of its own, a neighbour with one) magenta while the frame draws the fog (FogInFrame), yellow while it does not; the void
// proper tinted cyan; a pixel with a depth of its own that this pass fogs (FogInFrame off) tinted red. 2 - 4: the frame's own.
uniform float FogInFramePaint < hidden = true; > = 0.0;
// FOGFRAME-BEGIN (cleanroom/tests/fog_in_frame_test.cpp compiles the text between these marks and runs it on WARP against vr/fog_in_frame_math.h)
// [render] fog_in_frame: a pixel with no depth of its own is left to us by the frame, and there the colour is only the light
// the game's fire, spells and smoke laid over the black void (the frame fogged the scene and kept the effects apart). The
// fog of the far it stands for goes under that light, not over it: fogged away, the flame lost all its light on every
// pixel of the void beside a plank - thin lines along the fence behind a torch (test-0176, 128) - and over the sky it was
// faded by the fog of the ground below, while over the planks the frame left it whole.
float3 FrameVoidFog(float3 light, float3 fogColour, float t) { return fogColour * t + light; }
// FOGFRAME-END
// The part of the depth buffer the game draws the scene into (vrcam, from the game's
// viewport): 1 without an upscaler; DLSS draws at 0.5 - 0.67 of the screen into the top
// left of a screen-size buffer, so every read of the depth goes through DepthAt (2026-10-08).
uniform float2 DepthScale < hidden = true; > = float2(1.0, 1.0);
float4 DepthAt(float2 duv) {
    const float4 c = float4(duv * DepthScale, 0, 0);
    return OwnDepth ? tex2Dlod(FogDepthSmp, c) : tex2Dlod(FogDepthRsSmp, c);
}
// under 16: no depth bound
int DepthWidth() { return OwnDepth ? tex2Dsize(FogDepthSmp, 0).x : tex2Dsize(FogDepthRsSmp, 0).x; }

void VS_Fullscreen(in uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD)
{
    uv.x = (id == 2) ? 2.0 : 0.0;
    uv.y = (id == 1) ? 2.0 : 0.0;
    pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

float Hash(float2 p)
{
    // Dave Hoskins' hash12: no diagonal banding on integer cells
    float3 p3 = frac(float3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.x + p3.y) * p3.z);
}

float Noise(float2 p)
{
    const float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(Hash(i), Hash(i + float2(1.0, 0.0)), f.x),
                lerp(Hash(i + float2(0.0, 1.0)), Hash(i + float2(1.0, 1.0)), f.x), f.y);
}

float Fbm(float2 p)
{
    float v = 0.0, a = 0.5;
    [unroll] for (int i = 0; i < 5; ++i) { v += a * Noise(p); p = p * 2.03 + 17.1; a *= 0.5; }
    return v;
}

// Zenith-to-horizon gradient; below the horizon the haze darkens toward the ground.
float3 SkyGradient(float h)
{
    if (h < 0.0) return lerp(SkyHorizon, SkyHorizon * 0.55, saturate(-h * 3.0));
    return lerp(SkyHorizon, SkyZenith, pow(saturate(h), 0.45));
}

float3 BandAt(int slot, float4 t, bool night)
{
    if (night) {
        if (slot == 1) return tex2Dlod(SkyNBand1Smp, t).rgb;
        if (slot == 2) return tex2Dlod(SkyNBand2Smp, t).rgb;
        if (slot == 3) return tex2Dlod(SkyNBand3Smp, t).rgb;
        if (slot == 4) return tex2Dlod(SkyNBand4Smp, t).rgb;
        if (slot == 5) return tex2Dlod(SkyNBand5Smp, t).rgb;
        return tex2Dlod(SkyNBand6Smp, t).rgb;
    }
    if (slot == 1) return tex2Dlod(SkyBand1Smp, t).rgb;
    if (slot == 2) return tex2Dlod(SkyBand2Smp, t).rgb;
    if (slot == 3) return tex2Dlod(SkyBand3Smp, t).rgb;
    if (slot == 4) return tex2Dlod(SkyBand4Smp, t).rgb;
    if (slot == 5) return tex2Dlod(SkyBand5Smp, t).rgb;
    return tex2Dlod(SkyBand6Smp, t).rgb;
}
float3 CapAt(int slot, float4 t, bool night)
{
    if (night) {
        if (slot == 1) return tex2Dlod(SkyNCap1Smp, t).rgb;
        if (slot == 2) return tex2Dlod(SkyNCap2Smp, t).rgb;
        if (slot == 3) return tex2Dlod(SkyNCap3Smp, t).rgb;
        if (slot == 4) return tex2Dlod(SkyNCap4Smp, t).rgb;
        if (slot == 5) return tex2Dlod(SkyNCap5Smp, t).rgb;
        return tex2Dlod(SkyNCap6Smp, t).rgb;
    }
    if (slot == 1) return tex2Dlod(SkyCap1Smp, t).rgb;
    if (slot == 2) return tex2Dlod(SkyCap2Smp, t).rgb;
    if (slot == 3) return tex2Dlod(SkyCap3Smp, t).rgb;
    if (slot == 4) return tex2Dlod(SkyCap4Smp, t).rgb;
    if (slot == 5) return tex2Dlod(SkyCap5Smp, t).rgb;
    return tex2Dlod(SkyCap6Smp, t).rgb;
}

float3 PaintedSkyAt(float3 dir, float nightShare, float drift)
{
    const float el = degrees(asin(clamp(dir.y, -1.0, 1.0)));
    // two turns round the circle, drifting slowly so the clouds move
    const float u = atan2(dir.x, dir.z) / 3.14159265 + Timer * 0.000001 * drift;
    const float v = (65.0 - el) / 73.0;
    const float w = smoothstep(40.0, 62.0, el);
    const int slot = (int)(SkyTex + 0.5);
    const float n = saturate(nightShare);   // the night picture's share: the same clouds, at night
    float3 c = float3(0.0, 0.0, 0.0);
    if (w < 1.0) {
        const float4 t = float4(u, v, 0, 0);
        c = BandAt(slot, t, false);
        if (n > 0.0) c = lerp(c, BandAt(slot, t, true), n);
    }
    if (w > 0.0) {
        float3 z = SkyZenith;   // no zenith picture: the palette's colour
        if (SkyCapOn) {
            // the cloud layer straight overhead; one tile spans the whole cap
            const float2 p = dir.xz / max(dir.y, 0.2) * 0.4 + Timer * 0.0000004 * drift * float2(1.0, 0.3);
            const float4 t = float4(p, 0, 0);
            z = CapAt(slot, t, false);
            if (n > 0.0) z = lerp(z, CapAt(slot, t, true), n);
        }
        c = lerp(c, z, w);
    }
    return c;
}
float3 PaintedSky(float3 dir) { return PaintedSkyAt(dir, SkyNightMix, SkyDrift); }

float3 Sky(float3 dir)
{
#if D2R_ARCANE_SKY
    if (ArcaneSkyOn) return ArcaneSky(dir);
#endif
    if (SkyTex > 0.5) {   // ([frontend] SkySaturation: Unleashed PR #583, MPL 2.0)
        const float3 pc = PaintedSky(dir);
        return lerp(dot(pc, float3(0.2126, 0.7152, 0.0722)).xxx, pc, SkySaturation) * SkyBrightness;
    }
    const float h = dir.y;
    float3 c = SkyGradient(h);
    const float cs = saturate(dot(dir, normalize(SunDir)));
    const float3 sunTint = float3(1.0, 0.85, 0.6);
    c += SkySun * (pow(cs, 600.0) * 6.0 + pow(cs, 12.0) * 0.35) * sunTint;
    if (h > 0.0) {
        if (SkyStars > 0.0) {
            const float2 g = dir.xz / (h + 0.25) * 220.0;
            const float star = step(0.995, Hash(floor(g))) * smoothstep(0.35, 0.0, length(frac(g) - 0.5));
            c += SkyStars * star * saturate(h * 4.0);
        }
        if (SkyClouds > 0.0) {
            // A flat layer overhead: the direction meets it at dir.xz / dir.y.
            const float2 p = dir.xz / (h + 0.12) * 1.6 + Timer * 0.00001 * float2(1.0, 0.4);
            const float n = Fbm(p);
            const float edge = lerp(0.75, 0.3, saturate(SkyClouds));
            const float dens = smoothstep(edge, edge + 0.25, n) * smoothstep(0.0, 0.15, h);
            const float3 cloud = SkyHorizon * (0.75 + 0.6 * n) + SkySun * 0.15 * sunTint * pow(cs, 4.0);
            c = lerp(c, cloud, dens * 0.9);
        }
    }
    return c * SkyBrightness;
}

// The game's interface left over this frame (labels over monsters, names, chat), as vrcam
// copies it out of the game's interface layer: premultiplied colour, alpha = how much of the
// world shows through. From above it is taken out and drawn back on the labels' plane
// (LabelsOn); otherwise it stays in the picture and only tells the fog where not to lie
// (UiMaskOn): labels over the void were fogged with the particles (2026-10-04).
texture2D GameLayerTex : D2R_GAME_LAYER;
sampler2D GameLayerSmp { Texture = GameLayerTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = POINT; MagFilter = POINT; };
uniform bool UiMaskOn < hidden = true; > = false;
// Flat (a monitor), a menu open: the panel stays over the world. A pixel the panel covers keeps the game's colour whole, or the sky
// and the fog showed through the panel's own see-through parts (vrcam sets it; from sajmonsoft's flat fork, 2026-10).
uniform bool UiMaskSolid < hidden = true; > = false;
uniform bool UiMaskOff <
    ui_label = "Ignore the interface mask (test)";
    ui_tooltip = "Fog and sky over everything, the game's interface layer not looked at - to see whether a straight line "
                 "across the picture comes from it (act 2 town, 2026-10-07).";
> = false;

// How much fog a depth value gets, 0..1. Empty depth (the void) is far: full fog.
// How much the full fog covers, 0..1 (vrcam [fog] caves_strength in caves, else 1): below 1 the far end shows through.
uniform float FogStrength < hidden = true; > = 1.0;
// [fog] ease_in (vrcam): the fog eased in over its first 40 units, no hard ring round the hero - D2R VR Unleashed's (bearstonem, MPL 2.0),
// in a file of its own beside this one. 0 = the fog as before.
uniform float FogEaseIn < hidden = true; > = 0.0;
#include "D2R_FogEase_Unleashed.fxh"
float FogAt(float dist)
{
    return pow(saturate((dist - FogStart) / max(FogEnd - FogStart, 1.0)), FogCurve) * FogStrength * UnleashedFogEase(dist, FogStart, FogEaseIn);
}
float FogAmount(float depth)
{
    return FogAt(NearPlane / max(depth, 1e-7));    // reverse-Z infinite: d = near / z
}

// Value noise that repeats every `per` lattice cells: the ceiling's world x, z
// come wrapped on 64 tiles (vrcam), so everything on it must repeat with them.
float HashP(float2 i, float per) { return Hash(i - per * floor(i / per)); }
float NoiseP(float2 p, float per)
{
    const float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(HashP(i, per), HashP(i + float2(1.0, 0.0), per), f.x),
                lerp(HashP(i + float2(0.0, 1.0), per), HashP(i + float2(1.0, 1.0), per), f.x), f.y);
}

// How far the rock hangs down at q (tiles: world x, z / CeilScale), 0 = up at the
// plane .. 1 = CeilRelief below it. Lumpy stone: four octaves, 2 tiles and finer.
// (Stalactites as blunt cones in half the 2x2-tile cells were taken out: they read
// as little pyramids hanging in rows - the user, 2026-10-06.)
float CeilRockNoise(float2 q)
{
    float v = 0.0, a = 0.5, f = 0.5;
    [unroll] for (int i = 0; i < 4; ++i) { v += a * NoiseP(q * f, 64.0 * f); f *= 2.0; a *= 0.5; }
    return saturate(0.55 * v);
}

uniform float CeilRelief < hidden = true; > = 6.0;   // world units the rock hangs down, 0 = flat

// The cave ceiling along this eye's ray (dir: unit, in the world); false where the
// ray never meets it - looking level or down, or the eye above it - and the void
// stays as it was. Rock hanging from a plane CeilHeight over the hero's floor,
// CeilRelief deep: the ray is marched through that band (CeilSteps steps, then
// a secant between the last two). Lit from the hero, fading with the distance
// from him, and dimly from one fixed side; the hollows darker; the fog by its
// distance from the eye, as the walls get.
uniform int CeilSteps < hidden = true; > = 12;
uniform float CeilLightRadius < hidden = true; > = 25.0;   // world units from the hero where his light is down to half
// The stone's pictures, one per kind of dungeon (vrcam [ceiling] texture_<biome>; drawn by
// tools/casc_extract/gen_ceiling_from_ref.py): 4 slots, D2R_CEILING_1..4, the area's in
// CeilTexSlot - the act 1 caves' rock, the crypts' brick (2026-10-07). One picture spans
// 4 tiles: 64, the wrap, is a whole number of them. Without a file (CeilTexOn off) the
// stone is drawn here. A slot vrcam has no file for gets none, never sampled: an empty
// source, which ReShade skips. A file named that is not there failed ReShade's reload
// ("errors loading some effects") - the pictures are not in the repository (2026-10-13).
#ifndef D2R_CEILING_1
 #define D2R_CEILING_1 ""
#endif
#ifndef D2R_CEILING_2
 #define D2R_CEILING_2 D2R_CEILING_1
#endif
#ifndef D2R_CEILING_3
 #define D2R_CEILING_3 D2R_CEILING_1
#endif
#ifndef D2R_CEILING_4
 #define D2R_CEILING_4 D2R_CEILING_1
#endif
#ifndef D2R_CEILING_5
 #define D2R_CEILING_5 D2R_CEILING_1
#endif
#ifndef D2R_CEILING_6
 #define D2R_CEILING_6 D2R_CEILING_1
#endif
#ifndef D2R_CEILING_7
 #define D2R_CEILING_7 D2R_CEILING_1
#endif
#ifndef D2R_CEILING_8
 #define D2R_CEILING_8 D2R_CEILING_1
#endif
uniform bool CeilTexOn < hidden = true; > = true;
uniform float CeilTexSlot < hidden = true; > = 1.0;
texture2D CeilTex1 < source = D2R_CEILING_1; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex2 < source = D2R_CEILING_2; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex3 < source = D2R_CEILING_3; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex4 < source = D2R_CEILING_4; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex5 < source = D2R_CEILING_5; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex6 < source = D2R_CEILING_6; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex7 < source = D2R_CEILING_7; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
texture2D CeilTex8 < source = D2R_CEILING_8; > { Width = 1024; Height = 1024; Format = RGBA8; MipLevels = 11; };
sampler2D CeilSmp1 { Texture = CeilTex1; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp2 { Texture = CeilTex2; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp3 { Texture = CeilTex3; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp4 { Texture = CeilTex4; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp5 { Texture = CeilTex5; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp6 { Texture = CeilTex6; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp7 { Texture = CeilTex7; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
sampler2D CeilSmp8 { Texture = CeilTex8; AddressU = WRAP; AddressV = WRAP; MipFilter = LINEAR; };
static const float kCeilTexTiles = 4.0;
// World units one picture spans - its own per dungeon (vrcam [ceiling] tex_size_<biome>; 0 = 4 tiles):
// the sewers' brick wanted its own size, the tile grid (the height map) stays (the user, 2026-10-07)
uniform float CeilTexSize < hidden = true; > = 0.0;
float TexSpan() { return CeilTexSize > 0.5 ? CeilTexSize : kCeilTexTiles * CeilScale; }
float3 CeilPic(float2 uv, float lod)
{
    const int slot = (int)(CeilTexSlot + 0.5);
    if (slot == 2) return tex2Dlod(CeilSmp2, float4(uv, 0, lod)).rgb;
    if (slot == 3) return tex2Dlod(CeilSmp3, float4(uv, 0, lod)).rgb;
    if (slot == 4) return tex2Dlod(CeilSmp4, float4(uv, 0, lod)).rgb;
    if (slot == 5) return tex2Dlod(CeilSmp5, float4(uv, 0, lod)).rgb;
    if (slot == 6) return tex2Dlod(CeilSmp6, float4(uv, 0, lod)).rgb;
    if (slot == 7) return tex2Dlod(CeilSmp7, float4(uv, 0, lod)).rgb;
    if (slot == 8) return tex2Dlod(CeilSmp8, float4(uv, 0, lod)).rgb;
    return tex2Dlod(CeilSmp1, float4(uv, 0, lod)).rgb;
}

// The relief from the picture itself, not noise (the user, 2026-10-07: the sewers' bricks were flat
// paint): what stands out of the vault by CeilRelief - the light parts (1), the dark (-1), or the
// coloured (2: bricks in grey mortar). Against the picture's own blur, so the whole stays level.
// vrcam [ceiling] relief_pic_<biome>; 0 = the old lumpy noise.
uniform float CeilReliefPic < hidden = true; > = 0.0;
float PicRock(float2 q)
{
    const float2 uv = q * CeilScale / TexSpan();
    const float3 c = CeilPic(uv, 1.0), m = CeilPic(uv, 6.0);
    const int mode = (int)round(CeilReliefPic);
    float v, a;
    if (mode == 2) {
        v = (max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b))) / max(max(c.r, max(c.g, c.b)), 1e-3);
        a = (max(m.r, max(m.g, m.b)) - min(m.r, min(m.g, m.b))) / max(max(m.r, max(m.g, m.b)), 1e-3);
    } else {
        v = dot(c, float3(0.2126, 0.7152, 0.0722)); a = dot(m, float3(0.2126, 0.7152, 0.0722));
        if (mode < 0) { v = 1.0 - v; a = 1.0 - a; }
    }
    // the raised parts at 1 (hanging down the most), the joints at 0; bevelled edges, not cliffs
    // (at x5 the bricks' sides stood as lit icicles - 2026-10-07)
    return smoothstep(0.0, 1.0, saturate(0.5 + (v - a) * 2.5));
}
bool PicRelief() { return CeilTexOn && abs(CeilReliefPic) > 0.5; }
float CeilRock(float2 q) { return PicRelief() ? PicRock(q) : CeilRockNoise(q); }

// Torches light the ceiling (the user, 2026-10-06), found in the picture: fire is
// bright and warm. Each frame the brightest fire of each of 8 x 4 screen cells is
// placed in the world by the depth at it (TorchCandTex), and kept in a list of 16
// lights in the world (TorchTex) - matched to what is there already, new ones into
// free places - for CeilTorchMemory seconds after it was last seen, so the light
// stays when the torch leaves the view (looking straight up at the ceiling over it).
// Positions: the world's x, z wrapped on 64 tiles as the ceiling's; y over the hero's floor.
uniform bool CeilTorches < hidden = true; > = true;
uniform float CeilTorchRadius < hidden = true; > = 20.0;    // [ceiling] torch_radius: world units where a torch's light is down to half
// [ceiling] fire_nearer: world units a fire found in the picture is put nearer the eye, along its
// own line of sight (it stays on the flame on the screen). A flame is drawn without depth, so
// the depth at it is the wall's or the floor's behind it: the light on the ceiling sat behind
// the fire, not over it (the user, 2026-10-13).
uniform float CeilFireNearer < hidden = true; > = 0.0;
uniform float CeilTorchBright < hidden = true; > = 0.6;     // [ceiling] torch_brightness
uniform float CeilTorchMemory < hidden = true; > = 8.0;     // seconds a torch out of sight still lights
uniform float CeilFireGone < hidden = true; > = 0.3;        // seconds a fire that went out in plain view still lights (a spell's)
uniform float CeilHalo < hidden = true; > = 1.0;            // [ceiling] torch_halo: how much of the game's glow round a flame shows in a cave (1 = all)
uniform float FrameTime < source = "frametime"; >;
static const int kFireW = BUFFER_WIDTH / 16;
static const int kFireH = BUFFER_HEIGHT / 16;
texture2D FireTex { Width = BUFFER_WIDTH / 16; Height = BUFFER_HEIGHT / 16; Format = RGBA32F; };
sampler2D FireSmp { Texture = FireTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = POINT; MagFilter = POINT; };
texture2D TorchCandTex { Width = 32; Height = 2; Format = RGBA32F; };   // row 0: place, fire; row 1: colour
sampler2D TorchCandSmp { Texture = TorchCandTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = POINT; MagFilter = POINT; };
texture2D TorchTex { Width = 16; Height = 2; Format = RGBA32F; };       // row 0: place, strength; row 1: colour, life
sampler2D TorchSmp { Texture = TorchTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = POINT; MagFilter = POINT; };
texture2D TorchOldTex { Width = 16; Height = 2; Format = RGBA32F; };
sampler2D TorchOldSmp { Texture = TorchOldTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = POINT; MagFilter = POINT; };

float4 Texel(sampler2D s, int i, int row, float w, float h) { return tex2Dlod(s, float4((i + 0.5) / w, (row + 0.5) / h, 0, 0)); }
// a to b, the shortest way round the wrap
float3 WrapDelta(float3 a, float3 b)
{
    const float P = 64.0 * CeilScale;
    float3 d = b - a;
    d.xz -= P * round(d.xz / P);
    return d;
}

// The walls are wet rock: a glint where a light's half-way vector meets the normal
// (Blinn), on top of the diffuse. The ceiling had none and read as dry mud beside them.
uniform float CeilWet < hidden = true; > = 0.35;       // [ceiling] wet: how much the rock shines
uniform float CeilBump < hidden = true; > = 0.8;       // [ceiling] detail: world units the picture's light parts stand out
uniform float CeilContrast < hidden = true; > = 1.6;   // [ceiling] contrast: the picture's fine detail times this
// A light's falloff with k = distance / its radius: a bright spot (1.78 at the light), down
// to 1 at the radius, gone at twice it - a quick fall-off, "a bright spot" as the user asked.
// The old 1 / (1 + k^2) was so flat that a torch 9 units under the ceiling lit it almost as
// much 13 units aside as straight above: an even wash, not a spot (the user, 2026-10-07).
float Falloff(float k) { const float x = saturate(1.0 - 0.25 * k * k); return x * x * 1.78; }
float Glint(float3 nrm, float3 toLight, float3 toEye) { return pow(saturate(dot(nrm, normalize(toLight + toEye))), 40.0); }

// The torches' light on a point of the ceiling (wh: world, wrapped; nrm: into the air;
// v: toward the eye). x: diffuse, the colour; the glint in w.
float4 TorchLight(float3 wh, float3 nrm, float3 v)
{
    float3 sum = float3(0.0, 0.0, 0.0);
    float glint = 0.0;
    [loop] for (int i = 0; i < 16; ++i) {
        const float4 L = Texel(TorchSmp, i, 0, 16.0, 2.0);
        if (L.w <= 0.0) continue;
        const float4 C = Texel(TorchSmp, i, 1, 16.0, 2.0);
        const float3 dv = WrapDelta(wh, L.xyz);
        const float dist = length(dv);
        const float3 l = dv / max(dist, 1e-3);
        const float k = dist / max(CeilTorchRadius, 1.0);
        const float fall = Falloff(k) * L.w * saturate(C.w * 3.0);
        sum += C.rgb * fall * (0.35 + 0.65 * saturate(dot(nrm, l)));
        glint += fall * Glint(nrm, l, v);
    }
    return float4(sum, glint);
}

// The far wall (2026-10-07, the user: "paint the void in the distance - the cave's
// texture round the hero, 200 away"): past the floor's edge the void stayed black under
// the ceiling. A cylinder of the same stone CeilWallDist round the hero closes the cave:
// what the ceiling's ray does not meet first (looking level or down, or the ceiling past
// the wall) meets the wall, sunk in the fog by its distance like the rest. It goes with
// the hero - far off in the fog that does not show. 0 = none.
uniform float CeilWallDist < hidden = true; > = 200.0;   // [ceiling] wall_distance
// And a floor under the real one (the user, 2026-10-07): a ray going down past the drawn
// floor's edge meets stone CeilFloorDepth under the hero's floor before the wall. 0 = none.
uniform float CeilFloorDepth < hidden = true; > = 5.0;  // [ceiling] floor_depth

// A dome over what stands higher than the ceiling (the user, 2026-10-07: the cathedral's
// altar canopy rose through it - "bend the ceiling there, evenly, as a sphere"). Every
// frame a compute pass puts each drawn pixel back in the world and keeps the highest
// point per tile in a 64 x 64 map over the wrap (HBits, atomic max, in 1/16 units); the
// map keeps the most ever seen until the area changes (CeilMapGen, vrcam). Over a tile
// whose top is above the ceiling, the ceiling rises as a sphere CeilDomeRadius round,
// CeilDomeClear over that top, by CeilDomeMax at most; elsewhere it stays CeilHeight.
uniform bool CeilDome < hidden = true; > = false;           // [ceiling] dome_<biome>
uniform float CeilDomeRadius < hidden = true; > = 30.0;     // [ceiling] dome_radius_<biome>
uniform float CeilDomeMax < hidden = true; > = 30.0;        // [ceiling] dome_max_<biome>
uniform float CeilDomeClear < hidden = true; > = 3.0;       // world units over the top it covers
// Only what reaches over this gets a dome (the user, 2026-10-07: "a slider to find where to round
// it" - over the altar's canopy, not the columns); under the ceiling's height it is that height.
uniform float CeilDomeFind < hidden = true; > = 0.0;        // [ceiling] dome_find_<biome>
float DomeLine() { return max(CeilHeight, CeilDomeFind); }
uniform float CeilMapGen < hidden = true; > = 0.0;          // vrcam: another area - the map starts again
texture2D HBitsTex { Width = 64; Height = 64; Format = R32U; };
storage2D<uint> HBitsSt { Texture = HBitsTex; };
sampler2D<uint> HBitsSmp { Texture = HBitsTex; };
texture2D SupHiTex { Width = 64; Height = 64; Format = R32U; };   // this frame's points over the dome's line
storage2D<uint> SupHiSt { Texture = SupHiTex; };
sampler2D<uint> SupHiSmp { Texture = SupHiTex; };
texture2D SupTex { Width = 64; Height = 64; Format = RGBA32F; };      // a: those points, kept (not one bat - many)
sampler2D SupSmp { Texture = SupTex; MinFilter = POINT; MagFilter = POINT; };
texture2D SupOldTex { Width = 64; Height = 64; Format = RGBA32F; };
sampler2D SupOldSmp { Texture = SupOldTex; MinFilter = POINT; MagFilter = POINT; };
texture2D HMapTex { Width = 64; Height = 64; Format = R32F; };      // the highest point per tile, kept
sampler2D HMapSmp { Texture = HMapTex; AddressU = WRAP; AddressV = WRAP; MinFilter = POINT; MagFilter = POINT; };
texture2D HMapOldTex { Width = 64; Height = 64; Format = R32F; };
sampler2D HMapOldSmp { Texture = HMapOldTex; MinFilter = POINT; MagFilter = POINT; };
texture2D HMapGenTex { Width = 1; Height = 1; Format = R32F; };     // the CeilMapGen HMapOld belongs to
sampler2D HMapGenSmp { Texture = HMapGenTex; MinFilter = POINT; MagFilter = POINT; };

void RecordHeights(uint3 id, int eye)
{
    if (!CeilOn || !CeilDome || id.x >= BUFFER_WIDTH || id.y >= BUFFER_HEIGHT) return;
    const float2 uv = (id.xy + 0.5) / float2(BUFFER_WIDTH, BUFFER_HEIGHT);
    const float d = DepthAt(UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv).x;
    if (d <= 1e-6) return;
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0) * (NearPlane / d);
    const float3 off = eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0
                                : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1;
    const float P = 64.0 * CeilScale;
    if (abs(off.x) > 0.45 * P || abs(off.z) > 0.45 * P) return;   // a tile once round the wrap is another place
    const float3 e = eye == 0 ? CeilEye0 : CeilEye1;
    const float h = e.y + off.y;
    if (h < 1.0) return;   // the floor
    const float2 w = (e.xz + off.xz + (eye == 0 ? CeilHero0 : CeilHero1)) / CeilScale;
    const int2 cell = int2(w - 64.0 * floor(w / 64.0)) & 63;
    atomicMax(HBitsSt, cell, (uint)(min(h, 2000.0) * 16.0));
    if (h > DomeLine()) atomicAdd(SupHiSt, cell, 1u);
}
void CS_RecordHeights(uint3 id : SV_DispatchThreadID) { RecordHeights(id, 0); }
void CS_RecordHeightsR(uint3 id : SV_DispatchThreadID) { RecordHeights(id, 1); }
void CS_ClearHeights(uint3 id : SV_DispatchThreadID)
{
    tex2Dstore(HBitsSt, int2(id.xy), 0u);
    tex2Dstore(SupHiSt, int2(id.xy), 0u);
}
// the points over the dome's line, kept (none kept from another area)
float4 PS_SupMerge(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    const int2 c = int2(pos.xy);
    const bool same = abs(tex2Dfetch(HMapGenSmp, int2(0, 0)).x - CeilMapGen) < 0.5;
    const float old = same ? tex2Dfetch(SupOldSmp, c).a : 0.0;
    return float4(0.0, 0.0, 0.0, min(old + (float)tex2Dfetch(SupHiSmp, c).x, 1e6));
}
float4 PS_SupStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2Dfetch(SupSmp, int2(pos.xy)); }
// this frame's highest points on top of what was kept (none kept from another area)
float PS_HMapMerge(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    const int2 c = int2(pos.xy);
    const float now = tex2Dfetch(HBitsSmp, c).x / 16.0;
    const bool same = abs(tex2Dfetch(HMapGenSmp, int2(0, 0)).x - CeilMapGen) < 0.5;
    return max(now, same ? tex2Dfetch(HMapOldSmp, c).x : 0.0);
}
float PS_HMapStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2Dfetch(HMapSmp, int2(pos.xy)).x; }
float PS_HMapGenStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return CeilMapGen; }
// One smooth dome over each thing that stands over the ceiling (the user, 2026-10-07: "a flat
// ceiling, and over the church one even round dome" - a sphere per tile made it lumpy). A peak
// is a tile drawn over the ceiling often (not one bat) and the highest such within
// CeilDomeRadius; its dome stands over the middle of the tiles over the ceiling round it
// (weighted by how far they reach over), CeilDomeClear over the peak's top, an even half
// ellipsoid CeilDomeRadius round down to the ceiling. Each tile keeps its nearest peak, and a
// point takes the domes of the 3 x 3 tiles round it - all found in parallel, every frame.
texture2D PeakTex { Width = 64; Height = 64; Format = RGBA32F; };       // rg: the dome's middle (tiles, wrapped), b: its top, a: 1 = one
sampler2D PeakSmp { Texture = PeakTex; MinFilter = POINT; MagFilter = POINT; };
texture2D DomeSeedTex { Width = 64; Height = 64; Format = RGBA32F; };   // the nearest peak, as PeakTex
sampler2D DomeSeedSmp { Texture = DomeSeedTex; MinFilter = POINT; MagFilter = POINT; };
bool DomeTall(int2 c) { return tex2Dfetch(SupSmp, c & 63).a >= 100.0 && tex2Dfetch(HMapSmp, c & 63).x > DomeLine() + 0.5; }
float2 WrapTiles(float2 d) { return d - 64.0 * round(d / 64.0); }
float4 PS_Peaks(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (!CeilDome) return 0.0;
    const int2 c = int2(pos.xy);
    if (!DomeTall(c)) return 0.0;
    const float me = tex2Dfetch(HMapSmp, c).x;
    const float Rt = max(CeilDomeRadius, CeilScale) / CeilScale;   // tiles
    const int n = min((int)ceil(Rt), 8);
    float w = 0.0;
    float2 sum = 0.0;
    [loop] for (int y = -8; y <= 8; ++y) {
        if (abs(y) > n) continue;
        [loop] for (int x = -8; x <= 8; ++x) {
            if (abs(x) > n || length(float2(x, y)) > Rt) continue;
            const int2 cn = c + int2(x, y);
            if (!DomeTall(cn)) continue;
            const float h = tex2Dfetch(HMapSmp, cn & 63).x;
            // a higher one near (or as high, before this one): that one is the peak
            if (h > me || (h == me && (y < 0 || (y == 0 && x < 0)))) return 0.0;
            const float wi = h - DomeLine();
            w += wi; sum += wi * float2(x, y);
        }
    }
    const float2 mid = c + 0.5 + sum / max(w, 1e-3);
    return float4(mid - 64.0 * floor(mid / 64.0), me, 1.0);
}
float4 PS_DomeSeeds(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (!CeilDome) return 0.0;
    const int2 c = int2(pos.xy);
    const float Rt = max(CeilDomeRadius, CeilScale) / CeilScale;
    const int n = min((int)ceil(Rt) + 1, 9);
    float best = 1e6;
    float4 at = 0.0;
    [loop] for (int y = -9; y <= 9; ++y) {
        if (abs(y) > n) continue;
        [loop] for (int x = -9; x <= 9; ++x) {
            if (abs(x) > n) continue;
            const float4 pk = tex2Dfetch(PeakSmp, (c + int2(x, y)) & 63);
            if (pk.a < 0.5) continue;
            const float d = length(WrapTiles(pk.rg - (c + 0.5)));
            if (d < best) { best = d; at = pk; }
        }
    }
    return at;
}
// The ceiling's plane at q (tiles, wrapped): its own height, or a dome's
float CeilTopAt(float2 q)
{
    if (!CeilDome) return CeilHeight;
    float top = CeilHeight;
    const float R = max(CeilDomeRadius, CeilScale);
    const int2 c = int2(floor(q));
    [loop] for (int y = -1; y <= 1; ++y)
        [loop] for (int x = -1; x <= 1; ++x) {
            const float4 d = tex2Dfetch(DomeSeedSmp, (c + int2(x, y)) & 63);
            if (d.a < 0.5) continue;
            const float r = length(WrapTiles(q - d.rg)) * CeilScale / R;
            if (r >= 1.0) continue;
            top = max(top, CeilHeight + (d.b + CeilDomeClear - CeilHeight) * sqrt(1.0 - r * r));
        }
    return min(top, CeilHeight + max(CeilDomeMax, 0.0));
}

// The stone's underside at q (tiles, wrapped), over the hero's floor
float CeilUnder(float2 q)
{
    const float R = max(CeilRelief, 0.0);
    return CeilTopAt(q) - (R > 1e-3 ? R * CeilRock(q) : 0.0);
}

bool Ceiling(float3 dir, int eye, out float3 c, float tMax)
{
    c = float3(0.0, 0.0, 0.0);
    const float3 e = eye == 0 ? CeilEye0 : CeilEye1;
    const float2 hero = eye == 0 ? CeilHero0 : CeilHero1;   // the hero in the world (wrapped)
    const float R = max(CeilRelief, 0.0);
    const float3 back = eye == 0 ? CamBack0 : CamBack1;
    const float ahead = max(dot(dir, -back), 0.0);          // view depth per unit along the ray
    // the wall: where the ray leaves the cylinder (the eye is inside it)
    const float W = CeilWallDist;
    float tw = 1e9;
    if (W > 1.0) {
        const float qa = dot(dir.xz, dir.xz), qb = dot(e.xz, dir.xz), qc = dot(e.xz, e.xz) - W * W;
        if (qa > 1e-6) tw = (-qb + sqrt(max(qb * qb - qa * qc, 0.0))) / qa;
    }
    const bool ceilRay = CeilHeight - e.y > 0.0 && dir.y > 1e-3;
    // the floor under the floor: a plane, nearer than the wall
    float tf = 1e9;
    if (CeilFloorDepth > 0.0 && dir.y < -1e-3) tf = (-CeilFloorDepth - e.y) / dir.y;
    const bool onFloor = tf < tw;
    if (onFloor) tw = tf;
    if (!ceilRay && tw > 1e8) return false;
    float t = tw, h = 0.5;
    bool onWall = true;
    if (ceilRay) {
        // the band the rock hangs in: from its lowest reach to the plane (a dome's highest)
        const float topHi = CeilHeight + (CeilDome ? max(CeilDomeMax, 0.0) : 0.0);
        const float t0 = max(CeilHeight - R - e.y, 0.0) / dir.y;
        float t1 = min((topHi - e.y) / dir.y, tMax);
        if (t0 < tw) {
            // past the full fog nothing shows: the fog's colour, no march
            if (FogOn && FogStrength >= 0.999 && t0 * ahead > FogEnd) { c = FogColor; return true; }
            t = t1;
            if (R > 1e-3 || CeilDome) {
                if (FogOn) t1 = min(t1, FogEnd / max(ahead, 0.05));
                // the vault's thin ribs want finer steps than lumpy rock; a dome's band is tall
                const int n = clamp(CeilDome || PicRelief() ? max(CeilSteps, 32) : CeilSteps, 1, 64);
                const float dt = (t1 - t0) / n;
                float tPrev = t0, gPrev = -1.0;   // g: the ray's height above the rock's underside (> 0 = in the rock)
                [loop] for (int i = 0; i <= n; ++i) {
                    const float ti = t0 + dt * i;
                    const float2 q = (e.xz + dir.xz * ti + hero) / CeilScale;
                    const float g = e.y + dir.y * ti - CeilUnder(q);
                    if (g >= 0.0) {
                        t = ti;
                        if (i > 0) {
                            // halved 5 times between the last step outside and the first inside: the
                            // vault's edges against the far stone stood in steps (2026-10-07)
                            float ta = tPrev, tb = ti;
                            [loop] for (int b = 0; b < 5; ++b) {
                                const float tm = 0.5 * (ta + tb);
                                const float2 qm = (e.xz + dir.xz * tm + hero) / CeilScale;
                                if (e.y + dir.y * tm - CeilUnder(qm) >= 0.0) tb = tm; else ta = tm;
                            }
                            t = 0.5 * (ta + tb);
                        }
                        break;
                    }
                    tPrev = ti; gPrev = g;
                }
            }
            onWall = t > tw;   // the ceiling past the wall: the wall
            if (onWall) t = tw;
        }
    }
    const float3 hit = float3(e.x, e.y, e.z) + dir * t;     // less the hero (his feet)
    // Where on the stone, and its axes: on the ceiling the world's x, z (tiles); on the wall
    // round it and down (the angle round the hero times the radius, the height)
    float2 q;
    float3 nrm, tanU, tanV;
    if (!onWall) {
        q = (hit.xz + hero) / CeilScale;
        h = R > 1e-3 ? CeilRock(q) : 0.0;
        // the normal into the air (the rock is above): -(R dh/dx, 1, R dh/dz), and a dome's slope
        const float k = PicRelief() ? 0.02 : 0.08;   // tiles (a brick's joint is fine)
        const float ux = (CeilUnder(q + float2(k, 0.0)) - CeilUnder(q - float2(k, 0.0))) / (2.0 * k * CeilScale);
        const float uz = (CeilUnder(q + float2(0.0, k)) - CeilUnder(q - float2(0.0, k))) / (2.0 * k * CeilScale);
        nrm = normalize(float3(ux, -1.0, uz));
        tanU = float3(1.0, 0.0, 0.0); tanV = float3(0.0, 0.0, 1.0);
        if (abs(nrm.y) < 0.5) {
            // a raised wall: the picture along it and up it, not smeared down it from above
            const float2 side = normalize(nrm.xz);
            const float2 along = float2(-side.y, side.x);
            q = float2(dot(hit.xz + hero, along), -hit.y) / CeilScale;
            nrm = float3(side.x, 0.0, side.y);
            tanU = float3(along.x, 0.0, along.y); tanV = float3(0.0, -1.0, 0.0);
            h = 0.5;
        }
    } else if (onFloor) {
        q = (hit.xz + hero) / CeilScale;
        nrm = float3(0.0, 1.0, 0.0);
        tanU = float3(1.0, 0.0, 0.0); tanV = float3(0.0, 0.0, 1.0);
    } else {
        const float2 radial = hit.xz / max(length(hit.xz), 1e-3);
        q = float2(atan2(radial.y, radial.x) * W, -hit.y) / CeilScale;
        nrm = float3(-radial.x, 0.0, -radial.y);   // toward the hero
        tanU = float3(-radial.y, 0.0, radial.x); tanV = float3(0.0, -1.0, 0.0);
    }
    // The stone: the picture (its mip by one pixel's footprint, stretched where the ray
    // grazes), or dark brown-grey mottled. Its fine detail is pushed up (the picture less
    // its blur three mips up, times CeilContrast), and its light parts stand out of the
    // rock by CeilBump: the normal tilts with the picture's slope, so every grain and crack
    // catches the light the way the walls' normal maps do.
    float3 stone;
    if (CeilTexOn) {
        const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
        const float foot = t * 2.0 / (abs(sp.y) * BUFFER_HEIGHT) / max(-dot(dir, nrm), 0.05);   // world units
        const float lod = log2(max(foot / TexSpan() * 1024.0, 1.0));
        const float2 uvT = q * CeilScale / TexSpan();
        const float3 s0 = CeilPic(uvT, lod);
        const float3 blur = CeilPic(uvT, lod + 3.0);
        stone = max(blur + (s0 - blur) * CeilContrast, 0.0) * 0.55;
        // A finer layer: the same picture 5.3 times smaller, only its fine detail - one 1024 picture
        // over 40 units stood soft beside the game's walls (2026-10-07). Its own mips put it out far off.
        if (CeilFineDetail > 0.0) {
            const float k = 5.3, lodF = lod + log2(k);
            const float3 f0 = CeilPic(uvT * k + 0.37, lodF), f1 = CeilPic(uvT * k + 0.37, lodF + 2.0);
            stone = max(stone + (f0 - f1) * 0.55 * CeilFineDetail, 0.0);
        }
        const float du = exp2(lod) * 1.5 / 1024.0;   // a texel and a half at that mip, in uv
        const float3 lw = float3(0.2126, 0.7152, 0.0722);
        const float lx = dot(CeilPic(uvT + float2(du, 0.0), lod) - CeilPic(uvT - float2(du, 0.0), lod), lw);
        const float lz = dot(CeilPic(uvT + float2(0.0, du), lod) - CeilPic(uvT - float2(0.0, du), lod), lw);
        const float perWorld = 1.0 / (2.0 * du * TexSpan());   // the slope per world unit
        nrm = normalize(nrm - CeilBump * perWorld * (lx * tanU + lz * tanV));
    } else stone = lerp(float3(0.16, 0.13, 0.10), float3(0.30, 0.25, 0.20), NoiseP(q * 6.0, 384.0));
    // the hero's light (as from a torch at his shoulder), dying with the distance from
    // him - lit over his head, dark toward the walls, which hides where their tops meet
    // the ceiling - and a dim fixed fill from one side, so the far rock keeps a shape
    const float3 toEye = -dir;
    const float3 fromHero = float3(0.0, 0.7 * e.y, 0.0) - hit;
    const float3 lHero = fromHero / max(length(fromHero), 1e-3);
    const float dHero = length(fromHero) / max(CeilLightRadius, 1.0);
    const float fall = Falloff(dHero);
    // (the fill and the ambient kept low: with more, the rock went flat and grey - 2026-10-07)
    const float lit = 1.0 * fall * saturate(dot(nrm, lHero))
                    + 0.18 * saturate(dot(nrm, normalize(float3(0.5, -1.0, 0.3)))) + 0.04;
    float3 light = lit.xxx;
    float glint = 0.8 * fall * Glint(nrm, lHero, toEye);
    if (CeilTorches) {
        const float4 tl = CeilTorchBright * TorchLight(float3(hit.x + hero.x, hit.y, hit.z + hero.y), nrm, toEye);
        light += tl.rgb;
        glint += tl.w;
    }
    // the hollows (up at the plane) darker, the tips lighter; the glint is the light's own colour, not the stone's
    c = (stone * light + CeilWet * glint * float3(1.0, 0.9, 0.75)) * lerp(0.55, 1.0, h) * CeilBrightness;
    if (FogOn) c = lerp(c, FogColor, FogAt(t * ahead));
    return true;
}

// The depth of the first drawn surface straight below duv on the screen (down =
// one screen pixel down, in the depth's uv), 0 when nothing is drawn within
// 1024 pixels: doublings to the first hit (2, 4 ... 1024 pixels), then halvings
// between the last miss and that hit, to the pixel. The first hit alone moved
// in steps from row to row, and a big glow (a fire) over the void came out in
// bands of fog (2026-10-04).
// x: that depth, y: how many pixels down it was found (0 with nothing found).
float2 FirstDepthBelowAt(float2 duv, float down)
{
    float miss = 0.0, hit = 0.0;
    [unroll] for (int s = 1; s <= 10; ++s) {
        const float off = exp2((float)s);
        const bool drawn = DepthAt(duv + float2(0.0, down * off)).x > 1e-6;
        hit = hit > 0.0 ? hit : (drawn ? off : 0.0);
        miss = hit > 0.0 ? miss : off;
    }
    [unroll] for (int b = 0; b < 9; ++b) {
        const float mid = 0.5 * (miss + hit);
        const bool drawn = hit > 0.0 && DepthAt(duv + float2(0.0, down * mid)).x > 1e-6;
        hit = drawn ? mid : hit;
        miss = drawn ? miss : mid;
    }
    return hit > 0.0 ? float2(DepthAt(duv + float2(0.0, down * (hit + 1.0))).x, hit) : float2(0.0, 0.0);
}

// The fog of what is drawn without depth over the void, worked out at an eighth
// of the screen and blurred, so it changes smoothly across the picture. Worked out
// per pixel, from the ground straight below each one, neighbouring columns met
// different things below - tree edges, people, gaps - and rain, glows and the far
// trees of Kurast's docks came out cut into vertical bands (2026-10-05).
// The amount: that ground's fog - what stands over far ground goes with it, what
// stands over near ground (a torch's flame, the rain round the hero) stays clear.
texture2D VoidFogTex { Width = BUFFER_WIDTH / 8; Height = BUFFER_HEIGHT / 8; Format = R16F; };
texture2D VoidFogTmpTex { Width = BUFFER_WIDTH / 8; Height = BUFFER_HEIGHT / 8; Format = R16F; };
sampler2D VoidFogSmp { Texture = VoidFogTex; AddressU = CLAMP; AddressV = CLAMP; };
sampler2D VoidFogTmpSmp { Texture = VoidFogTmpTex; AddressU = CLAMP; AddressV = CLAMP; };

float PS_VoidFog(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (!FogOn || DepthWidth() < 16) return 0.0;
    const float2 duv = UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv;
    const float down = UpsideDown ? -BUFFER_RCP_HEIGHT : BUFFER_RCP_HEIGHT;
    const float2 hit = FirstDepthBelowAt(duv, down);
    // As much fog as the thing stands on that ground: what hangs higher over it
    // on the screen keeps more of its light (rain over the hero, sparks), fading
    // out from 64 to 512 pixels up - at 32..256 far smoke over the far ground
    // shone through the fog (2026-10-05). Nothing drawn below: no fog from here.
    // (One column only: the nearest of nine cut a torch's glow into bars.)
    return hit.y > 0.0 ? FogAmount(hit.x) * (1.0 - smoothstep(64.0, 512.0, hit.y)) : 0.0;
}
// 9 taps two small texels apart (+-64 screen pixels), binomial weights; across, then down.
// Across only left a torch's glow in bars; the far water's edge the down blur
// thinned is taken in the main pass (the ground right below wins, see there).
float PS_VoidFogBlurH(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    const float2 st = float2(16.0 * BUFFER_RCP_WIDTH, 0.0);
    float t = 70.0 * tex2Dlod(VoidFogSmp, float4(uv, 0, 0)).x;
    t += 56.0 * (tex2Dlod(VoidFogSmp, float4(uv + st, 0, 0)).x + tex2Dlod(VoidFogSmp, float4(uv - st, 0, 0)).x);
    t += 28.0 * (tex2Dlod(VoidFogSmp, float4(uv + 2.0 * st, 0, 0)).x + tex2Dlod(VoidFogSmp, float4(uv - 2.0 * st, 0, 0)).x);
    t += 8.0 * (tex2Dlod(VoidFogSmp, float4(uv + 3.0 * st, 0, 0)).x + tex2Dlod(VoidFogSmp, float4(uv - 3.0 * st, 0, 0)).x);
    t += tex2Dlod(VoidFogSmp, float4(uv + 4.0 * st, 0, 0)).x + tex2Dlod(VoidFogSmp, float4(uv - 4.0 * st, 0, 0)).x;
    return t / 256.0;
}
float PS_VoidFogBlurV(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    const float2 st = float2(0.0, 16.0 * BUFFER_RCP_HEIGHT);
    float t = 70.0 * tex2Dlod(VoidFogTmpSmp, float4(uv, 0, 0)).x;
    t += 56.0 * (tex2Dlod(VoidFogTmpSmp, float4(uv + st, 0, 0)).x + tex2Dlod(VoidFogTmpSmp, float4(uv - st, 0, 0)).x);
    t += 28.0 * (tex2Dlod(VoidFogTmpSmp, float4(uv + 2.0 * st, 0, 0)).x + tex2Dlod(VoidFogTmpSmp, float4(uv - 2.0 * st, 0, 0)).x);
    t += 8.0 * (tex2Dlod(VoidFogTmpSmp, float4(uv + 3.0 * st, 0, 0)).x + tex2Dlod(VoidFogTmpSmp, float4(uv - 3.0 * st, 0, 0)).x);
    t += tex2Dlod(VoidFogTmpSmp, float4(uv + 4.0 * st, 0, 0)).x + tex2Dlod(VoidFogTmpSmp, float4(uv - 4.0 * st, 0, 0)).x;
    return t / 256.0;
}

// ---- The torches' light: finding fire, placing it, keeping it --------------------------

// How much a colour looks like fire: bright, red well over blue.
float Fireness(float3 c) { return saturate((c.r - 0.65) * 4.0) * saturate((c.r - c.b - 0.3) * 3.0); }

// Each texel: the most fire-like of 4 x 4 pixels of its 16 x 16 block (x), where (yz),
// and how much fire the block holds (w: the sum over the 16). The interface is left
// out: the bottom of the screen, and the game's own layer's letters.
float4 PS_Fire(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (!CeilOn || !CeilTorches) return 0.0;
    const float2 corner = floor(pos.xy) * 16.0;
    float best = 0.0, sum = 0.0;
    float2 at = float2(0.0, 0.0);
    [unroll] for (int y = 0; y < 4; ++y)
        [unroll] for (int x = 0; x < 4; ++x) {
            const float2 p = (corner + float2(x, y) * 4.0 + 2.0) * float2(BUFFER_RCP_WIDTH, BUFFER_RCP_HEIGHT);
            float s = p.y < 0.88 ? Fireness(tex2Dlod(FogColorSmp, float4(p, 0, 0)).rgb) : 0.0;
            if (UiMaskOn) s *= saturate(tex2Dlod(GameLayerSmp, float4(p, 0, 0)).a);
            sum += s;
            if (s > best) { best = s; at = p; }
        }
    return float4(best, at, sum);
}

// Each of the 32 candidates: the brightest fire of its screen cell (8 x 4), put in the
// world by the depth there. A flame is often drawn without depth: what it stands on
// right under it (the brazier) is nearer than what is behind it, and is taken instead.
float4 TorchCands(float4 pos, int eye)
{
    if (!CeilOn || !CeilTorches) return 0.0;
    const int idx = (int)pos.x, row = (int)pos.y;
    const int cw = (kFireW + 7) / 8, ch = (kFireH + 3) / 4;
    const int gx = idx % 8, gy = idx / 8;
    float best = 0.0;
    float2 at = float2(0.0, 0.0);
    int2 bt = int2(0, 0);
    [loop] for (int y = 0; y < ch; ++y)
        [loop] for (int x = 0; x < cw; ++x) {
            const int2 t = int2(gx * cw + x, gy * ch + y);
            if (t.x >= kFireW || t.y >= kFireH) continue;
            const float4 f = Texel(FireSmp, t.x, t.y, (float)kFireW, (float)kFireH);
            if (f.x > best) { best = f.x; at = f.yz; bt = t; }
        }
    if (best < 0.05) return 0.0;
    // the fire round the brightest point, 5 x 5 blocks (80 px): how big the flame is on the screen
    float area = 0.0;
    [unroll] for (int ay = -2; ay <= 2; ++ay)
        [unroll] for (int ax = -2; ax <= 2; ++ax) {
            const int2 t = bt + int2(ax, ay);
            if (t.x >= 0 && t.y >= 0 && t.x < kFireW && t.y < kFireH) area += Texel(FireSmp, t.x, t.y, (float)kFireW, (float)kFireH).w;
        }
    const float2 duv = UpsideDown ? float2(at.x, 1.0 - at.y) : at;
    const float own = DepthAt(duv).x;
    const float2 below = FirstDepthBelowAt(duv, UpsideDown ? -BUFFER_RCP_HEIGHT : BUFFER_RCP_HEIGHT);
    float d = own;
    if (below.y > 0.0 && below.y <= 64.0 && below.x > own * 1.1) d = below.x;
    if (d <= 1e-6) return 0.0;
    const float zBehind = NearPlane / d;                // along the view: what is behind the flame
    if (FogOn && zBehind > FogEnd) return 0.0;
    const float z = max(zBehind - CeilFireNearer, min(zBehind, 2.0));   // the flame in front of it (CeilFireNearer)
    const float2 ndc = float2(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0) * z;
    const float3 off = eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0
                                : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1;
    const float3 e = eye == 0 ? CeilEye0 : CeilEye1;
    const float2 hero = eye == 0 ? CeilHero0 : CeilHero1;
    const float P = 64.0 * CeilScale;
    float3 w = float3(e.x + off.x + hero.x, e.y + off.y, e.z + off.z + hero.y);
    w.xz -= P * floor(w.xz / P);
    // The light by the flame's size in the world: its area on the screen grows as the
    // square of nearness, so it is taken back by the distance (30 units = as seen).
    // A torch's flame ~ 1; a candle's or an ember's a small part - a small fire, a dim light.
    const float res = BUFFER_HEIGHT / 1350.0;   // more pixels to the same flame on a taller screen
    const float size = area * (zBehind / 30.0) * (zBehind / 30.0) / (res * res);   // as before CeilFireNearer: it moves the light, not dims it
    const float strength = saturate(size / 40.0);
    if (strength < 0.02) return 0.0;
    if (row == 0) return float4(w, strength);
    const float3 col = tex2Dlod(FogColorSmp, float4(at, 0, 0)).rgb;
    return float4(col / max(col.r, 1e-3), 1.0);
}
float4 PS_TorchCands(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return TorchCands(pos, 0); }
float4 PS_TorchCandsR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return TorchCands(pos, 1); }

// A kept light on this eye's screen (2026-10-11, [ceiling] fire_from_picture: any fire
// lights the ceiling, spells too). x: 1 = in view, nothing nearer in front of it; y: the
// fire in the picture round it (FireTex's sums over 5 x 5 blocks, 80 px). The memory is
// for fire out of sight - behind the view or a wall; a spell's fire that went out in
// plain view is gone, and a torch beside a brighter one in its cell (no candidate of its
// own) still burns.
float2 FireInView(float3 w, int eye)
{
    const float3 e = eye == 0 ? CeilEye0 : CeilEye1;
    const float2 hero = eye == 0 ? CeilHero0 : CeilHero1;
    const float3 dv = WrapDelta(float3(e.x + hero.x, e.y, e.z + hero.y), w);
    const float3 R = eye == 0 ? CamRight0 : CamRight1, U = eye == 0 ? CamUp0 : CamUp1, B = eye == 0 ? CamBack0 : CamBack1;
    const float z = -dot(dv, B);   // along the view, as TorchCands placed it
    if (z < 1.0) return 0.0;
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float2 ndc = float2(sp.x * dot(dv, R) / z - sp.z, sp.y * dot(dv, U) / z - sp.w);
    if (abs(ndc.x) > 0.95 || abs(ndc.y) > 0.95) return 0.0;
    const float2 at = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (at.y >= 0.88) return 0.0;   // the interface's strip: never looked at for fire
    const float2 duv = UpsideDown ? float2(at.x, 1.0 - at.y) : at;
    const float d = DepthAt(duv).x;
    if (d > 1e-6 && NearPlane / d < z - 6.0) return 0.0;   // a wall or a monster in front of it
    const int2 b = int2(at * float2(kFireW, kFireH));
    float fire = 0.0;
    [unroll] for (int y = -2; y <= 2; ++y)
        [unroll] for (int x = -2; x <= 2; ++x) {
            const int2 t = b + int2(x, y);
            if (t.x >= 0 && t.y >= 0 && t.x < kFireW && t.y < kFireH) fire += Texel(FireSmp, t.x, t.y, (float)kFireW, (float)kFireH).w;
        }
    return float2(1.0, fire);
}

// The list of 16 torches: a torch already there is moved toward the candidate seen
// near it and lives on; one not seen fades over CeilTorchMemory seconds out of sight,
// CeilFireGone in plain view with no fire left there; a place that was free takes the
// next candidate no torch is near (the n-th free place the n-th such candidate, so
// every place picks a different one). Two torches that came together keep the first.
float4 TorchMerge(float4 pos, int eye)
{
    if (!CeilOn || !CeilTorches) return 0.0;
    const int i = (int)pos.x, row = (int)pos.y;
    const float near = 4.0;   // world units: the same torch
    const float4 p0 = Texel(TorchOldSmp, i, 0, 16.0, 2.0), c0 = Texel(TorchOldSmp, i, 1, 16.0, 2.0);
    if (c0.w > 0.0) {
        [loop] for (int k = 0; k < 16; ++k) {
            if (k >= i) break;
            if (Texel(TorchOldSmp, k, 1, 16.0, 2.0).w > 0.0 && length(WrapDelta(p0.xyz, Texel(TorchOldSmp, k, 0, 16.0, 2.0).xyz)) < near)
                return 0.0;
        }
        float bestD = near;
        int bestJ = -1;
        [loop] for (int j = 0; j < 32; ++j) {
            const float4 q = Texel(TorchCandSmp, j, 0, 32.0, 2.0);
            if (q.w < 0.05) continue;
            const float dj = length(WrapDelta(p0.xyz, q.xyz));
            if (dj < bestD) { bestD = dj; bestJ = j; }
        }
        if (bestJ >= 0) {
            const float4 q = Texel(TorchCandSmp, bestJ, 0, 32.0, 2.0);
            if (row == 0) return float4(p0.xyz + WrapDelta(p0.xyz, q.xyz) * 0.3, lerp(p0.w, q.w, 0.3));
            return float4(lerp(c0.rgb, Texel(TorchCandSmp, bestJ, 1, 32.0, 2.0).rgb, 0.3), 1.0);
        }
        const float2 seen = FireInView(p0.xyz, eye);
        if (seen.x > 0.5 && seen.y > 0.25) return row == 0 ? p0 : float4(c0.rgb, 1.0);   // still burning there
        const float life = c0.w - FrameTime * 0.001 / max(seen.x > 0.5 ? CeilFireGone : CeilTorchMemory, 0.05);
        if (life <= 0.0) return 0.0;
        return row == 0 ? p0 : float4(c0.rgb, life);
    }
    int rank = 0;   // free places before this one
    [loop] for (int k2 = 0; k2 < 16; ++k2) {
        if (k2 >= i) break;
        if (Texel(TorchOldSmp, k2, 1, 16.0, 2.0).w <= 0.0) ++rank;
    }
    int n = 0;
    [loop] for (int j2 = 0; j2 < 32; ++j2) {
        const float4 q = Texel(TorchCandSmp, j2, 0, 32.0, 2.0);
        if (q.w < 0.05) continue;
        bool taken = false;
        [loop] for (int k3 = 0; k3 < 16; ++k3)
            if (Texel(TorchOldSmp, k3, 1, 16.0, 2.0).w > 0.0 && length(WrapDelta(q.xyz, Texel(TorchOldSmp, k3, 0, 16.0, 2.0).xyz)) < near) { taken = true; break; }
        [loop] for (int k4 = 0; k4 < 32; ++k4) {
            if (taken || k4 >= j2) break;
            const float4 o = Texel(TorchCandSmp, k4, 0, 32.0, 2.0);
            if (o.w >= 0.05 && length(WrapDelta(q.xyz, o.xyz)) < near) taken = true;
        }
        if (taken) continue;
        if (n == rank) return row == 0 ? q : float4(Texel(TorchCandSmp, j2, 1, 32.0, 2.0).rgb, 1.0);
        ++n;
    }
    return 0.0;
}
float4 PS_TorchMerge(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return TorchMerge(pos, 0); }
float4 PS_TorchMergeR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return TorchMerge(pos, 1); }
float4 PS_TorchStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2D(TorchSmp, uv); }

// The glow and the flames the game draws over the void (no depth there), warm only (not the grey
// spill round people), averaged into 1/8 and 1/32 of the screen with how much of each block is
// void: a cut thing's place is filled from the void round it, smoothly, whatever its size.
texture2D VoidGlow8Tex { Width = BUFFER_WIDTH / 8; Height = BUFFER_HEIGHT / 8; Format = RGBA16F; };
sampler2D VoidGlow8Smp { Texture = VoidGlow8Tex; AddressU = CLAMP; AddressV = CLAMP; };
texture2D VoidGlow32Tex { Width = BUFFER_WIDTH / 32; Height = BUFFER_HEIGHT / 32; Format = RGBA16F; };
sampler2D VoidGlow32Smp { Texture = VoidGlow32Tex; AddressU = CLAMP; AddressV = CLAMP; };
float4 PS_VoidGlow8(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (!CeilOn || SkyOn) return 0.0;
    const int2 base = int2(pos.xy) * 8;
    float4 sum = 0.0;
    [loop] for (int y = 0; y < 8; y += 2)
        [loop] for (int x = 0; x < 8; x += 2) {
            const float2 u = (base + int2(x, y) + 0.5) / float2(BUFFER_WIDTH, BUFFER_HEIGHT);
            if (DepthAt(UpsideDown ? float2(u.x, 1.0 - u.y) : u).x > 1e-6) continue;
            const float3 c = tex2Dlod(FogColorSmp, float4(u, 0, 0)).rgb;
            sum += float4(c * saturate((c.r - c.b) * 15.0), 1.0);
        }
    return sum / 16.0;   // premultiplied: rgb = glow x the void's share, a = the void's share
}
float4 PS_VoidGlow32(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (!CeilOn || SkyOn) return 0.0;
    const int2 base = int2(pos.xy) * 4;
    float4 sum = 0.0;
    [loop] for (int y = 0; y < 4; ++y)
        [loop] for (int x = 0; x < 4; ++x)
            sum += tex2Dfetch(VoidGlow8Smp, base + int2(x, y));
    return sum / 16.0;
}
float3 VoidGlowAt(float2 uv)
{
    const float4 g8 = tex2Dlod(VoidGlow8Smp, float4(uv, 0, 0));
    const float4 g32 = tex2Dlod(VoidGlow32Smp, float4(uv, 0, 0));
    const float3 wide = g32.a > 1e-3 ? g32.rgb / g32.a : 0.0;
    const float3 close = g8.a > 1e-3 ? g8.rgb / g8.a : wide;
    return lerp(wide, close, saturate(g8.a * 4.0));
}

// The view's direction through a screen point, in the world (y up)
float3 ViewDir(float2 uv, int eye)
{
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
    return eye == 0 ? normalize(v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0) : normalize(v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1);
}
// [sky] game_sky: a pixel of the game's dome (or the void) - what lies at or past kDomeBand (98 %) of its radius from the eye. The depth is
// the view's (reversed Z: near / the depth along the view), a plane: off the view's middle the dome's depth is near / (radius x cos) - the
// pixel's view ray at depth 1 (its length 1 / cos) brings it back to the distance. Taken by the depth alone (d <= SkyDomeDepth) only the dome
// within 11.5 degrees of the view's middle was the dome (cos 0.98): Serg on 0.192.7, flat F2 (90 / 91.webp) - a disc straight ahead in the
// night picture, the rest of the dome the game's own colours ("старое небо меняет цвет, а купол нет").
bool DomeAt(float2 uv, int eye, float d)
{
    if (!SkyByGame) return false;
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float2 t = float2((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y);
    return d <= SkyDomeDepth * sqrt(1.0 + dot(t, t));
}
// [fog] fog_into_sky (Serg: level 74's fog "делает прозрачным, надо так сделать везде"): the fog's colour at a point is the sky straight
// behind it, as [sky] arcane_fog's (ArcaneHaze) - the act's painted sky, its low part sunk into the act's fog colour as the sky itself is
// drawn (SkyFogHorizon, the game's dome: DomeHorizon). The far land fades into what is behind it, not into a flat colour. The game's fog
// only (GameFogTrue; Serg: our own fog stays as it was) and shipped off - far objects came out see-through (0.188.4, 53.webp). vrcam
// sets it in the open air with an act's sky and the game's fog drawn only.
uniform bool FogIntoSky < hidden = true; > = false;
// [frontend] fog: a drawn pixel fogged by its own depth, not the farthest of its five - a leaf's edge against the act's far backdrop took the
// backdrop's full fog and stood as a bright fringe round every branch (Serg 2026-11-26)
uniform bool FogOwnDepth < hidden = true; > = false;
float3 SkyBehind(float3 dir)
{
    const float3 s = Sky(dir);
    return FogFixed ? lerp(s, FogColor, 1.0 - smoothstep(-0.03, 0.2, dir.y)) : s;
}

// The game's dome as our old sky looks (Serg on 0.192.3: "почему наш купол темней чем старый эффект неба", "купол не меняет цвет"). The
// dome is our painted day sky in the game's scene - its tone map, the area's colour grading and exposure on it (as on the game's fog: act 4's
// #5A2712 came out (57, 29, 9)); and the game's unlit material keeps it at day all night. Our sky is drawn in the picture's own colours, by
// day and night ([sky] day_night: the night picture mixed in by SkyNightMix, or the day one dimmed by DayNightMul).
// - [sky] dome_true_colour (DomeGainOn): DomeSeen measures, over the dome's own pixels high above the horizon, what our painted day sky is
//   there (PaintedSkyAt, no drift: the dome has none) against what the game shows - a gain per channel, eased over the frames - and each
//   dome pixel is multiplied by it: the game's own picture brought to our sky's colours, no hand-set number.
// - [sky] day_night (DomeNightMix / DomeDayMul, vrcam as for our sky): the night picture mixed in by the same share, else dimmed the same.
// - [sky] dome_in_game_colour (DomeInGame; Serg on 0.192.8 / 0.192.12: "почему до сих пор контур" - the trees' edges, blended by the game
//   into the dome before we recoloured it, stayed light): the game samples vrcam's texture for the dome, baked with the same night, dimming
//   and gain (vr/sky/dome_atlas.h) - the dome is drawn right before the trees go over it, and nothing here recolours it. DomeSeen then
//   measures the dome as baked against what our sky would be, night and dimming in: the next gain is the one the bake used
//   (D2RVR_DOME_GAIN) times what is still off.
uniform bool DomeLook < hidden = true; > = false;
uniform bool DomeInGame < hidden = true; > = false;
uniform bool DomeGainOn < hidden = true; > = false;
// The measure spread over presents (Serg: "мерить раз в 10 секунд ... по 10 точек брать с кадра"): a 10 x 5 grid of points, one row of
// 10 a present (DomeSeenStep 0 .. 4, vrcam; -1: none), its sums gathered in DomeSumTex over the five, the gain from them at the last - a
// new measure every 10 s. One pixel walking 192 points each present held a small card's whole effect (PC2 2026-10-31: 51 -> 64 frames/s):
// now no present reads more than 10 points in a row
uniform int DomeSeenStep < hidden = true; > = -1;
uniform bool DomeSeenNow < hidden = true; > = false;   // (DomeSeenStep >= 0: the measure's passes drawn this present - vr/fx_pass_keep.h)
uniform bool DomeSeenFresh < hidden = true; > = true;  // (a measure after a new area or period: its gain whole, not eased - the last was another place's)
static const int kDomeSeenRows = 5, kDomeSeenCols = 10;
uniform float DomeNightMix < hidden = true; > = 0.0;
uniform float DomeDayMul < hidden = true; > = 1.0;
uniform float DomeBright < hidden = true; > = 1.0;   // the act's sky brightness ([sky] brightness_<act>), as our sky's
// D2R_DOME_MEASURE (vrcam: [sky] dome_tint with dome_true_colour): the measure's textures, functions and passes compiled in at all - off (the
// three baked skies, the default) none of it is made, drawn or scheduled
#ifndef D2R_DOME_MEASURE
#define D2R_DOME_MEASURE 0
#endif
#if D2R_DOME_MEASURE
texture2D DomeSeenTex { Width = 1; Height = 1; Format = RGBA16F; };
texture2D DomeSeenOldTex { Width = 1; Height = 1; Format = RGBA16F; };
sampler2D DomeSeenSmp { Texture = DomeSeenTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D DomeSeenOldSmp { Texture = DomeSeenOldTex; MinFilter = POINT; MagFilter = POINT; };
texture2D DomeBakedGainTex : D2RVR_DOME_GAIN;   // vrcam's: the gain its last bake used (1 x 1 RGBA16F, a = 1 once baked; unbound: zero)
sampler2D DomeBakedGainSmp { Texture = DomeBakedGainTex; MinFilter = POINT; MagFilter = POINT; };
// the measure's sums: texel 0 what our painted sky is at the points (rgb) and how many (a), texel 1 what the game shows there
texture2D DomeSumTex { Width = 2; Height = 1; Format = RGBA32F; };
texture2D DomeSumOldTex { Width = 2; Height = 1; Format = RGBA32F; };
sampler2D DomeSumSmp { Texture = DomeSumTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D DomeSumOldSmp { Texture = DomeSumOldTex; MinFilter = POINT; MagFilter = POINT; };
bool DomeMeasuring() { return DomeLook && DomeGainOn && DomeSeenNow && DomeSeenStep >= 0 && SkyByGame && SkyTex > 0.5 && DepthWidth() >= 16; }
// This present's row of points added to the sums (its first row starts them again); each texel walks the row's 10 points
float4 DomeSum(int texel, int eye)
{
    const float4 old = tex2Dfetch(DomeSumOldSmp, int2(texel, 0));
    if (!DomeMeasuring()) return old;
    float4 acc = DomeSeenStep == 0 ? 0.0 : old;
    const int y = min(DomeSeenStep, kDomeSeenRows - 1);
    [loop] for (int x = 0; x < kDomeSeenCols; ++x) {
        const float2 p = float2((x + 0.5) / kDomeSeenCols, (y + 0.5) / kDomeSeenRows * HudTop);
        const float d = DepthAt(UpsideDown ? float2(p.x, 1.0 - p.y) : p).x;
        if (!DomeAt(p, eye, d)) continue;   // (not the dome)
        const float3 dir = ViewDir(p, eye);
        if (dir.y < 0.25) continue;   // (high above the horizon: no fog, no horizon band on it)
        if (texel == 0)
            acc += float4(DomeInGame ? PaintedSkyAt(dir, DomeNightMix, 0.0) * DomeBright * DomeDayMul : PaintedSkyAt(dir, 0.0, 0.0) * DomeBright, 1.0);
        else acc.rgb += tex2Dlod(FogColorSmp, float4(p, 0, 0)).rgb;
    }
    return acc;
}
// The gain, at the measure's last row only (from the five rows' sums); else as it was
float4 DomeSeen(int eye)
{
    const float4 old = tex2Dfetch(DomeSeenOldSmp, int2(0, 0));
    if (!DomeMeasuring() || DomeSeenStep != kDomeSeenRows - 1) return old;   // (kept: back at once)
    const float4 w = tex2Dfetch(DomeSumSmp, int2(0, 0));
    const float3 seen = tex2Dfetch(DomeSumSmp, int2(1, 0)).rgb;
    if (w.a < 4.0) return old;   // (too little of the dome in view: the last)
    float3 gain = clamp(w.rgb / max(seen, 1e-3), 0.25, 8.0);
    if (DomeInGame) {   // (the dome as baked: the bake's gain times what is still off)
        const float4 b = tex2Dfetch(DomeBakedGainSmp, int2(0, 0));
        gain = clamp((b.a > 0.5 ? b.rgb : 1.0) * w.rgb / max(seen, 1e-3), 0.05, 20.0);
    }
    return float4(old.a > 0.5 && !DomeSeenFresh ? lerp(old.rgb, gain, 0.5) : gain, 1.0);   // (the 10-minute ones half way)
}
float4 PS_DomeSum(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DomeSum((int)pos.x, 0); }
float4 PS_DomeSumR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DomeSum((int)pos.x, 1); }
float4 PS_DomeSumStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2Dfetch(DomeSumSmp, int2(pos.xy)); }
float4 PS_DomeSeen(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DomeSeen(0); }
float4 PS_DomeSeenR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DomeSeen(1); }
float4 PS_DomeSeenStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2Dfetch(DomeSeenSmp, int2(0, 0)); }
#endif
float3 DomeLookOf(float2 uv, int eye, float3 colour)
{
    [branch] if (!DomeLook || DomeInGame) return colour;   // (in the game: drawn so - DomeInGame)
    float3 c = colour;
#if D2R_DOME_MEASURE
    const float4 g = tex2Dfetch(DomeSeenSmp, int2(0, 0));
    if (DomeGainOn && g.a > 0.5) c *= g.rgb;
#endif
    [branch] if (DomeNightMix > 0.0 && SkyTex > 0.5) c = lerp(c, PaintedSkyAt(ViewDir(uv, eye), 1.0, 0.0) * DomeBright, saturate(DomeNightMix));
    return c * DomeDayMul;
}

// [sky] dome_fog_horizon: a pixel of the game's dome, its low part into the act's fog colour - the same blend as our sky's (SkyFogHorizon)
float3 DomeHorizon(float2 uv, int eye, float3 colour)
{
    if (!DomeFogHorizon || !FogFixed || ArcaneSkyOn) return colour;
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
    const float3 dir = eye == 0 ? normalize(v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0)
                                : normalize(v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1);
    return lerp(colour, FogColor, 1.0 - smoothstep(-0.03, 0.2, dir.y));
}

// [fog] light (FogLight): one depth read; the void gets the sky (or the fog's colour), with what the game drew there without depth (glows,
// sparks) laid over it as light and the interface low on the screen kept as it is - by its brightness alone, no mask of it.
float3 LightFog(float2 uv, int eye, float3 colour, float d)
{
    if (DomeAt(uv, eye, d)) return DomeHorizon(uv, eye, DomeLookOf(uv, eye, colour));   // ([sky] game_sky: the game's dome there, as our sky looks; its low part into the fog)
    if (d > 1e-6 && (!FogOn || FogInFrame)) return colour;
    float3 fogColour = FogColor;
    float3 sky = 0.0;
    if (SkyOn) {
        const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
        const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
        const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
        const float3 dir = eye == 0 ? normalize(v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0)
                                    : normalize(v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1);
        if (d <= 1e-6) {
            sky = Sky(dir);
            if ((FogOn || SkyFogHorizon) && FogFixed && !ArcaneSkyOn) sky = lerp(sky, FogColor, 1.0 - smoothstep(-0.03, 0.2, dir.y));
        } else if (!FogFixed) {
            const float3 fogDir = normalize(float3(dir.x, clamp(dir.y, -0.1, 0.15), dir.z));
            fogColour = (SkyTex > 0.5 ? PaintedSky(fogDir) : SkyGradient(fogDir.y)) * SkyBrightness;
        }
    }
    if (d > 1e-6) return lerp(colour, fogColour, FogAmount(d));
    // the void
    const float luma = dot(colour, float3(0.2126, 0.7152, 0.0722));
    if (uv.y >= HudTop && luma > 0.03) return colour;
    if (SkyOn) return sky + colour * smoothstep(0.03, 0.08, luma);
    return FogOn ? lerp(colour, fogColour, FogAmount(0.0)) : colour;
}

// [frontend] the main menu's act scenes under our sky: D2R VR Unleashed's (Kudlatytrue, PR #583; MPL 2.0), in a file of its own beside
// this one; DepthFogWorld calls it at the places marked [frontend].
#include "D2R_Frontend_Unleashed.fxh"
float3 DepthFogWorld(float4 pos, float2 uv, int eye)
{
    const float3 colour = tex2D(FogColorSmp, uv).rgb;
    const float2 duv = UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv;
    const float d = DepthAt(duv).x;

    // No depth at all (ReShade's Generic Depth off, or nothing picked): every
    // pixel read as the void, the fog covered the HUD and the sky filled every
    // dark speck of the ground. ReShade then binds a tiny empty texture, not a
    // screen-sized buffer. (Probing for empty depth low on the screen was wrong:
    // looking up, the sky is down there too, and the sky went out.)
    if (DepthWidth() < 16) return colour;
    [branch] if (FogLight) return LightFog(uv, eye, colour, d);

    // The pixel's four neighbours. Where the drawn distance ends, the far
    // ground has single empty pixels (depth 0): each was taken for the void,
    // got the sky, and the sky showed through the fog as dots along the
    // horizon. The void is now only where the pixel AND its neighbours are
    // empty; the fog takes the farthest of the five (reverse-Z: the smallest),
    // which also drowns single near pixels the game's dithered transparencies
    // leave in far ground.
    const float2 px = float2(BUFFER_RCP_WIDTH, BUFFER_RCP_HEIGHT);
    const float d1 = DepthAt(duv + float2(px.x, 0)).x;
    const float d2 = DepthAt(duv - float2(px.x, 0)).x;
    const float d3 = DepthAt(duv + float2(0, px.y)).x;
    const float d4 = DepthAt(duv - float2(0, px.y)).x;
    const float dNear = max(max(d, d1), max(max(d2, d3), d4));
    const float dFar = min(min(d, d1), min(min(d2, d3), d4));
    if (DomeAt(uv, eye, dNear)) return DomeHorizon(uv, eye, DomeLookOf(uv, eye, colour));   // ([sky] game_sky: the game's dome - no sky or fog of ours over it; its low part into the fog's colour)

    float3 fogColour = FogColor;
    if (SkyOn || CeilOn) {
        const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
        const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
        const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
        const float3 dir = eye == 0 ? normalize(v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0)
                                    : normalize(v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1);
        const float dither = (Hash(pos.xy) - 0.5) / 255.0;
        // What the game drew above the ceiling - the barracks' wall corners, crosses on the
        // wall tops - pierced the vault (the user's screenshot, 2026-10-07). The drawn
        // point is put back in the world by its depth (the same frame as the ceiling's:
        // the eye less the hero's feet); above the plane, the ceiling is drawn in its place.
        // A rim pixel with no depth of its own but a drawn neighbour takes the neighbour's:
        // left out, the cut shapes stayed outlined in black on the vault.
        const float dPt = d > 1e-6 ? d : dNear;
        // [frontend] (D2R_Frontend_Unleashed.fxh, MPL 2.0): the main menu's sky looked up ONCE for all its places below, and only while
        // one of them is on (in a game none is) - each Sky() is the whole sky inlined (Unleashed 9a276e5: four made the build 2.5 times longer)
        const bool frontOn = FrontSkyWanted();
        float3 frontSky = float3(0.0, 0.0, 0.0);
        [branch] if (frontOn) frontSky = Sky(dir) + dither;
        if (frontOn && dPt > 1e-6) {   // [frontend] cut: another act's scene beside this one's goes to our sky
            float3 frontC;
            const float3 offC = (eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0
                                          : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1) * (NearPlane / dPt);
            if (FrontCut(uv, duv, px, offC, dPt, colour, frontSky, frontC)) return frontC;
        }
        // What the ceiling is wanted for here, and as far along the ray as: 1 a cut point, 2 a point
        // behind a wall at the floor's edge, 3 the void. ONE call of Ceiling for all three - three of
        // them inlined made the shader take 164 s to build (2026-10-07).
        int ceilMode = 0;
        float ceilLim = 1e9;
        if (CeilOn && !SkyOn && dPt > 1e-6) {
            const float3 off = (eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0
                                         : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1) * (NearPlane / dPt);
            // A flame drawn (without depth) over a cut cross went with it: the cross stood black
            // in the fire (2026-10-07). What is fire in the pixel - warm, or bright - is laid
            // back over the vault as light; the stone of the cross, dim, is not.
            // The cut follows the stone's underside, not the plane: a cathedral's columns end
            // where the vault comes down to them (2026-10-07).
            const float3 eP = eye == 0 ? CeilEye0 : CeilEye1;
            const float2 heroP = eye == 0 ? CeilHero0 : CeilHero1;
            const float2 qPt = (eP.xz + off.xz + heroP) / CeilScale;
            // the point's height over the stone's underside there (> 0: above it)
            const float hPt = eP.y + off.y - CeilUnder(qPt);
            if (ShowCeilingCut) {
                if (frac((eP.y + off.y) / 5.0) < 0.04) return 1.0;
                // the columns the vault stands on (and the band their tops are looked for in)
                if (hPt > 0.2) return float3(1.0, 0.0, 0.0);   // cut: the vault is drawn there
                return hPt > 0.2 ? float3(1.0, 0.0, 0.0)
                                 : lerp(float3(0.0, 0.0, 1.0), float3(0.0, 1.0, 0.0), saturate(1.0 + hPt / max(CeilHeight, 1.0)));
            }
            if (hPt > 0.2) { ceilMode = 1; ceilLim = length(off); }
        }
        // Nothing drawn here: the void, unless a HUD piece lies over it. Outdoors
        // the sky fills it; in a cave the ceiling, where this ray meets it - where
        // it does not, the void goes on as before (fogged below).
        float3 sky = float3(0.0, 0.0, 0.0);
        bool back = false;
        // A rim: no depth here, but something drawn beside it. The game's picture of anything over the void is a pixel larger than its
        // depth, its edge blended into the void's black, and the sky was not painted there: a dark outline round every roof, treetop and
        // far building against the sky, which eyes by turns moved off them in every other frame of each eye (pcvr's owner, Kurast Docks,
        // 2026-10-25). With SkyOverRims the sky goes there too. Only at an edge - at most two of the four neighbours drawn: a single empty
        // pixel in the far ground stays fogged as before (the dots along the horizon). bearstonem/d2r-pcvr 4071a4a (MIT).
        bool rim = false;
        if (ceilMode == 0 && dNear > 1e-6 && d <= 1e-6 && SkyOn && SkyOverRims)
            rim = (d1 > 1e-6 ? 1 : 0) + (d2 > 1e-6 ? 1 : 0) + (d3 > 1e-6 ? 1 : 0) + (d4 > 1e-6 ? 1 : 0) <= 2;
        if (frontOn && ceilMode == 0) {   // [frontend] sky_edges: an edge against the void, the rest of the pixel sky
            float3 frontC;
            if (FrontEdge(uv, px, d, d1, d2, d3, d4, dNear, colour, frontSky, frontC)) return frontC;
        }
        if (ceilMode == 0 && (dNear <= 1e-6 || rim)) {
            if (SkyOn) {
                sky = Sky(dir);
                // with the act's own fog colour the sky's low part sinks into it too:
                // the fogged land meets the sky without an edge
                // (not under the Arcane Sanctuary's sky: it is all round, below too, and its fog is the sky itself)
                if ((FogOn || SkyFogHorizon) && FogFixed && !ArcaneSkyOn) sky = lerp(sky, FogColor, 1.0 - smoothstep(-0.03, 0.2, dir.y));
                back = true;
            } else ceilMode = 3;
        }
        if (ceilMode != 0) {
            float3 cc;
            const bool got = Ceiling(dir, eye, cc, ceilLim);
            if (ceilMode == 1 && got) {
                // and bright: torch-lit stone is warm too, and a cut dome on a wall top stood
                // through the ceiling as a ghost in the catacombs (2026-10-07)
                const float peak = max(colour.r, max(colour.g, colour.b));
                const float warm = smoothstep(0.1, 0.3, colour.r - colour.b);
                const float fire = smoothstep(0.5, 0.85, peak) * max(warm, smoothstep(0.85, 1.0, peak));
                // Under it, the game's glow and flames over the void round it, filled in smoothly
                // (VoidGlow): its own lit stone must not show - the domes on the catacombs' walls
                // stood lit beside a flame, or black where 8 samples found no glow (2026-10-07).
                const float3 halo = VoidGlowAt(uv) * saturate(CeilHalo);
                // (eased in over 1.5 units it let the cut caps' outlines through - kept hard, 2026-10-07)
                return cc + dither + lerp(halo, colour, fire);
            }
            if (ceilMode == 3) { back = got; sky = cc; }
        }
        if (frontOn && !back && ceilMode == 0) {   // [frontend] sky_blend: the painted sky's dark edge, far off, into our sky
            float3 frontC;
            if (FrontBlend(d, dir, colour, frontSky, frontC)) return frontC;
        }
        if (back) {
            if (frontOn && FrontVoidCut(dir)) return sky + dither;   // [frontend] cut: another act's sky card, by its direction
            const float luma = dot(colour, float3(0.2126, 0.7152, 0.0722));
            // A rim is dim as what it rims (about 0.1): the sky takes it unless it is clearly light - a glow's edge beside a brazier
            // stays, laid over the sky as below.
            const float k = rim ? 1.0 - smoothstep(0.15, 0.35, luma) : 1.0 - smoothstep(0.03, 0.08, luma);
            // The interface over the void keeps its own colour; its dark parts are the void.
            const bool hud = HudByEyes && uv.y >= HudTop && tex2Dlod(HudMaskSmp, float4(uv, 0, 0)).r > 0.0;
            if (hud) return lerp(colour, sky + dither, k);
            // Anything else here was drawn without depth over the game's black void -
            // particles, grass, glows, the far trees of Kurast's docks. It is laid OVER
            // the sky as light, not in place of it: the dark leaves of those trees took
            // the sky's place and stood in the fog as holes in the shape of trees, and a
            // glow's dim rim, darker than the sky, ringed it in black (2026-10-05).
            // It is fogged as the first drawn surface straight BELOW it on the screen -
            // what it stands on or above: a flame gets its brazier's (clear), grass at
            // the end of the drawn ground that far ground's (gone). With nothing drawn
            // below, it is in the void: gone.
            // How much: the fog of the ground below, blurred (VoidFogTex). But ground
            // right below - 2 to 16 pixels down - wins with its own fog: the blur ran
            // the sky's none into the far ground at the horizon, and the foam along the
            // far water's edge stood out of the fog there (2026-10-05).
            float tf = 0.0;
            if (FogOn && k < 0.999) {
                tf = saturate(tex2Dlod(VoidFogSmp, float4(uv, 0, 0)).x);
                const float down = UpsideDown ? -px.y : px.y;
                float dn = 0.0;
                [unroll] for (int s2 = 1; s2 <= 4; ++s2) {
                    const float dd = DepthAt(duv + float2(0.0, down * exp2((float)s2))).x;
                    dn = dn > 0.0 ? dn : dd;
                }
                if (dn > 1e-6) tf = max(tf, FogAmount(dn));
            }
            // Only what is clearly off black: the near-black spill the game leaves round
            // people and trees over the void, added in full, stood as a pale haze round
            // them (2026-10-05). k fades it in over the same 0.03..0.08 as the void test.
            // Over the cave ceiling the torches' own halo - a flat glow the game draws for the
            // black void - is kept at CeilHalo (1 = whole: "do not dim the halo", the user,
            // 2026-10-07); the flame itself, bright, always stays.
            float keep = 1.0, seen = 1.0 - k;
            if (!SkyOn) {
                keep = lerp(saturate(CeilHalo), 1.0, smoothstep(0.45, 0.85, max(colour.r, max(colour.g, colour.b))));
                // a halo's dim red rim is under the void's 0.03..0.08 too: over the ceiling it ended
                // short of where it ran on the wall (2026-10-07). Warm is a flame's light, not the
                // grey spill round people - it stays.
                seen = max(seen, saturate((colour.r - colour.b) * 15.0));
            }
            // ([render] fog_in_frame: the effects' light at full, as the frame leaves it over the planks - FrameVoidFog)
            const float3 shown = sky + dither + colour * (seen * (1.0 - (FogInFrame ? 0.0 : tf)) * keep);
            return FogInFramePaint > 0.5 && FogInFramePaint < 1.5 ? lerp(shown, float3(0.0, 1.0, 1.0), 0.5) : shown;
        }
        const float3 fogDir = normalize(float3(dir.x, clamp(dir.y, -0.1, 0.15), dir.z));
        if (SkyOn && !FogFixed) fogColour = (SkyTex > 0.5 ? PaintedSky(fogDir) : SkyGradient(fogDir.y)) * SkyBrightness + dither;
#if D2R_ARCANE_SKY
        // [sky] arcane_fog: the Arcane Sanctuary's fog is its sky straight behind the point (vrcam turns FogOn on there only then)
        if (ArcaneSkyOn && ArcaneFogIntoSky) fogColour = ArcaneHaze(dir) + dither;
#endif
    }
    if (!FogOn) return colour;
    // [render] fog_in_frame: a drawn pixel was fogged in the game's frame already, by its own depth, its effects laid over
    // it there. The same pixels as the frame's: its own depth, not the five's (a pixel of the void beside an object stays
    // ours, fogged here as before; the frame's fog leaves the void alone)
    if (FogInFrame && !ShowDistance && d > 1e-6) return colour;

    // The depth smeared: the fog of a 3x3 grid FogBlur pixels apart, averaged
    // (the fog, not the depth - an empty pixel is "far", not a zero to average).
    // 3x3, not 5x5: 25 taps per pixel in both eyes at 180 frames a second cost
    // the pair rate - 58..87 pairs/s instead of 90, and every missing pair
    // was a repeated frame in the headset.
    // Only neighbours whose fog is near this pixel's own are taken (within 0.25):
    // averaged whole, the far water beside a man got a share of his near-nothing
    // and stood round him as a dark rim FogBlur pixels wide (2026-10-05). The far
    // ground's holes and specks melt as before - their fog is the same.
    float t = FogAmount(FogOwnDepth && d > 1e-6 ? d : dFar);
    if (FogBlur >= 0.5) {
        const float t0 = t;
        float sum = 0.0, wsum = 0.0;
        [unroll] for (int y = -1; y <= 1; ++y)
            [unroll] for (int x = -1; x <= 1; ++x) {
                const float ts = FogAmount(DepthAt(duv + float2(x, y) * px * FogBlur).x);
                const float w = 1.0 - saturate(abs(ts - t0) * 4.0);
                sum += ts * w; wsum += w;
            }
        t = (sum + t0) / (wsum + 1.0);
    }
    if (ShowDistance) return t.xxx;
    // [render] fog_in_frame: here only a pixel without a depth of its own (one with it returned above): the effects' light
    // over the void, the fog of the far under it
    if (FogInFramePaint > 0.5 && FogInFramePaint < 1.5) {   // [debug] fog_in_frame_paint 1: which way this pass took the pixel
        if (d <= 1e-6) return FogInFrame ? float3(1.0, 0.0, 1.0) : float3(1.0, 1.0, 0.0);
        if (!FogInFrame) return lerp(lerp(colour, fogColour, t), float3(1.0, 0.0, 0.0), 0.3);
    }
    if (FogInFrame) return FrameVoidFog(colour, fogColour, t);
    // [fog] spare_effects: only the opaque scene's share of the pixel is fogged (the game's transparent
    // effects of this frame, vr/fog_spare.h)
    if (SpareOn) {
        const float4 sp = float4(uv * DepthScale, 0.0, 0.0);   // the game's targets, as its depth: at its render size (DLSS), never upside down
        t *= OpaqueShare(tex2Dlod(SpareResolvedSmp, sp).rgb, tex2Dlod(SpareAccumSmp, sp), tex2Dlod(SpareRevealSmp, sp),
                         tex2Dlod(SpareGlowSmp, sp).rgb);
    }
    // In a cave a torch's halo is laid over the far floor too, and the fog took it away with
    // the floor: the floor's edge stood as a black cut-out in the middle of the glow
    // (2026-10-07). The halo is warm - red well over blue - and the cave's rock is not: what
    // is warm keeps its light through the fog (CeilHalo of it), as it does over the void.
    if (CeilOn && !SkyOn) {
        const float warm = smoothstep(0.05, 0.25, colour.r - colour.b);
        return lerp(colour, fogColour, t) + colour * (t * warm * saturate(CeilHalo));
    }
    return lerp(colour, fogColour, t);
}
// [fog] game_fog_match: the game's fog shows the act's colour through the area's colour grading (Serg, act 4, 49 / 50.webp: the far land
// a flat (57, 29, 9) silhouette under the sky's low part in his #5A2712 = (91, 40, 18)). FogSeen measures what the game's fog
// shows where it is complete - the darkest of the fully fogged far points on a grid (a glow over one only brightens it), eased over
// the frames -, and GameFogTrue moves each fogged pixel by the game's own amount toward the act's colour: complete, exactly it.
uniform bool GameFogMatch < hidden = true; > = false;
// What the game's fog pass computes now (vrcam, vr/game_fog_vr.h and shared/dxbc_fog_height.h): its distance is the point's whole length
// from the eye; its share the exponential of its density and plane, or ([fog] game_fog_our_curve) our curve with its own start, end,
// curve and strength; ([fog] game_fog_height) times saturate((top - h) / soft), h the point's height above the eye (top 1e9: none)
uniform float GameFogDensity < hidden = true; > = 0.0;
uniform float GameFogPlane < hidden = true; > = 1.0;
uniform bool GameFogOurCurve < hidden = true; > = false;
uniform float4 GameFogCurve < hidden = true; > = float4(0.0, 1.0, 1.0, 1.0);   // start, end, curve, strength
uniform float2 GameFogTopSoft < hidden = true; > = float2(1e9, 1.0);
// vrcam [fog] game_fog_before_fx with our own fog ([fog] game_fog=0): the step before the game's transparent resolve laid OUR fog (FogAt by
// the view's depth, as FogAmount) in the scene's units - through the area's grading as the game's would be: its share is that curve
uniform bool GameFogByDepth < hidden = true; > = false;
// The measure spread over presents, as the dome's (PC2 2026-10-31: one pixel walking 16 x 12 points each present, both eyes, a long
// serial chain on a small card's critical path): a row of 10 points a present (FogSeenStep 0 .. 4, vrcam; FogSeenNow: the passes drawn),
// the darkest complete point gathered in FogMinTex (rgb, its luma in a), the colour from it at the last row; a new measure every 2 s
uniform int FogSeenStep < hidden = true; > = -1;
uniform bool FogSeenNow < hidden = true; > = false;
// D2R_FOG_MEASURE (vrcam: [fog] fog_colour_measured with game_fog_match): the measure compiled in at all - off (the default: the fog's colour
// is the sky's, a number) none of it is made, drawn or scheduled
#ifndef D2R_FOG_MEASURE
#define D2R_FOG_MEASURE 0
#endif
#if D2R_FOG_MEASURE
texture2D FogMinTex { Width = 1; Height = 1; Format = RGBA32F; };
texture2D FogMinOldTex { Width = 1; Height = 1; Format = RGBA32F; };
sampler2D FogMinSmp { Texture = FogMinTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D FogMinOldSmp { Texture = FogMinOldTex; MinFilter = POINT; MagFilter = POINT; };
texture2D FogSeenTex { Width = 1; Height = 1; Format = RGBA16F; };
texture2D FogSeenOldTex { Width = 1; Height = 1; Format = RGBA16F; };
sampler2D FogSeenSmp { Texture = FogSeenTex; MinFilter = POINT; MagFilter = POINT; };
sampler2D FogSeenOldSmp { Texture = FogSeenOldTex; MinFilter = POINT; MagFilter = POINT; };
#endif
// The game's fog's share at a screen point (its depth d): the void and the game's dome get none
float GameFogAt(float2 uv, int eye, float d)
{
    if (d <= 1e-6 || DomeAt(uv, eye, d)) return 0.0;
    if (GameFogByDepth) return FogAmount(d);
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
    const float3 w = eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0 : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1;
    const float3 at = w * (NearPlane / d);   // reverse-Z infinite: the view depth is near / z; the point from the eye, in the world
    const float dist = length(at);
    float a;
    if (GameFogOurCurve)
        a = pow(saturate((dist - GameFogCurve.x) / max(GameFogCurve.y - GameFogCurve.x, 1.0)), GameFogCurve.z) * GameFogCurve.w;
    else
        a = 1.0 - min(1.0, exp(-GameFogDensity * (dist / max(GameFogPlane, 1.0) - 1.0)));
    return a * saturate((GameFogTopSoft.x - at.y) / max(GameFogTopSoft.y, 1e-3));
}
#if D2R_FOG_MEASURE
// This present's row: the darkest point where the game's fog is complete, kept against the rows before (its first row starts again)
float4 FogMin(int eye)
{
    const float4 old = tex2Dfetch(FogMinOldSmp, int2(0, 0));
    if (!GameFogMatch || !FogSeenNow || FogSeenStep < 0 || DepthWidth() < 16) return old;
    float4 acc = FogSeenStep == 0 ? float4(0.0, 0.0, 0.0, 1e9) : old;
    const float y = min(FogSeenStep, 4);
    [loop] for (int x = 0; x < 10; ++x) {
        const float2 p = float2((x + 0.5) / 10.0, (y + 0.5) / 5.0 * HudTop);
        if (GameFogAt(p, eye, DepthAt(UpsideDown ? float2(p.x, 1.0 - p.y) : p).x) < 0.99 * (GameFogOurCurve ? GameFogCurve.w : 1.0)) continue;
        const float3 c = tex2Dlod(FogColorSmp, float4(p, 0, 0)).rgb;
        const float l = dot(c, float3(0.2126, 0.7152, 0.0722));
        if (l < acc.a) acc = float4(c, l);
    }
    return acc;
}
float4 FogSeen(int eye)
{
    const float4 old = tex2Dfetch(FogSeenOldSmp, int2(0, 0));
    if (!GameFogMatch || DepthWidth() < 16) return float4(0, 0, 0, 0);
    if (!FogSeenNow || FogSeenStep != 4) return old;
    const float4 m = tex2Dfetch(FogMinSmp, int2(0, 0));
    if (m.a > 1e8) return old;   // none complete in view: the last
    return float4(old.a > 0.5 ? lerp(old.rgb, m.rgb, 0.5) : m.rgb, 1.0);   // (a measure in 2 s: half way each)
}
float4 PS_FogMin(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return FogMin(0); }
float4 PS_FogMinR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return FogMin(1); }
float4 PS_FogMinStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2Dfetch(FogMinSmp, int2(0, 0)); }
float4 PS_FogSeen(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return FogSeen(0); }
float4 PS_FogSeenR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return FogSeen(1); }
float4 PS_FogSeenStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2Dfetch(FogSeenSmp, int2(0, 0)); }
#endif
// The game's pass gives scene x (1 - a) + its fog x a; shown through the grading its fog is `seen` (at the complete share `full` over
// dark far land: seen / full). Each pixel is moved by a x (the act's colour - that): complete, exactly the act's colour; none, untouched.
// Then the share the game's pass left out (Serg, act 4: "старый хороший, новый ничего не скрывает"): [fog] game_fog_height thins it from
// game_fog_top - game_fog_soft above the eye (5 units as shipped) - every far terrace, wall and plane higher than the eye stood almost
// clear -, and the exponential (ReShade's path) is not our curve. Our own fog's share here - its curve by the view's depth, no height
// limit - is made up by a lerp toward the same colour: (want - a) / (1 - a) of what is left. The game's dome is never touched (its sky
// overhead stays clear, its low part DomeHorizon's).
float3 GameFogTrue(float2 uv, int eye, float3 colour)
{
    [branch] if (!GameFogMatch || !FogFixed || DepthWidth() < 16) return colour;
    const float d = DepthAt(UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv).x;
    if (d <= 1e-6 || DomeAt(uv, eye, d)) return colour;
    const float a = GameFogAt(uv, eye, d);
    const float want = pow(saturate((NearPlane / d - GameFogCurve.x) / max(GameFogCurve.y - GameFogCurve.x, 1.0)), GameFogCurve.z) * GameFogCurve.w;
    if (max(a, want) < 0.002) return colour;
    // ([fog] fog_into_sky: toward the sky straight behind the point, as our own fog)
    const float3 target = FogIntoSky && !ArcaneSkyOn ? SkyBehind(ViewDir(uv, eye)) : FogColor;
    float3 c = colour;
#if D2R_FOG_MEASURE
    // Moved toward the colour, never past it: where the depth and the picture disagree - a fence's or a tree's edge against the dome, its
    // depth the fence's, its colour already lighter than the fog the game laid there - the whole move overshot into a white outline round
    // every silhouette (Serg on 0.192.34, Rogue camp at night, 119.webp). A pixel the game fogged as the depth says is moved as before.
    // The game's fog only: our effect's fog in the step (GameFogByDepth) moved as it was (Serg: the old fog not touched)
    const float4 seen = tex2Dfetch(FogSeenSmp, int2(0, 0));
    if (seen.a > 0.5) {
        const float3 moved = c + a * (target - seen.rgb / (GameFogOurCurve ? max(GameFogCurve.w, 0.05) : 1.0));
        c = GameFogByDepth ? max(moved, 0.0) : clamp(moved, min(c, target), max(c, target));
    }
#endif
    return lerp(c, target, want > a ? saturate((want - a) / max(1.0 - a, 1e-3)) : 0.0);
}

// The interface keeps its own colour: the fog and the sky only where the layer lets the world through.
float3 DepthFog(float4 pos, float2 uv, int eye)
{
    const float3 fogged = GameFogTrue(uv, eye, DepthFogWorld(pos, uv, eye));
    [branch] if (!UiMaskOn || UiMaskOff) return fogged;
    float ui = 1.0 - saturate(tex2Dlod(GameLayerSmp, float4(uv, 0, 0)).a);
    if (UiMaskSolid && ui > 0.02) ui = 1.0;
    return lerp(fogged, tex2D(FogColorSmp, uv).rgb, ui);
}
float3 PS_DepthFog(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DepthFog(pos, uv, 0); }
float3 PS_DepthFogR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DepthFog(pos, uv, 1); }

bool SameInBothEyes(float2 uv)
{
    if (uv.y < HudTop || uv.x < 0.0 || uv.x > 1.0) return false;
    // the pixel and the ones above and below: one equal pixel is noise
    // (written out: as a loop the compiler would not unroll it, and the whole effect failed)
    const float2 px = float2(0.0, 1.0 / BUFFER_HEIGHT);
    const float3 d0 = abs(tex2Dlod(HudCurSmp, float4(uv - px, 0, 0)).rgb - tex2Dlod(HudPrevSmp, float4(uv - px, 0, 0)).rgb);
    const float3 d1 = abs(tex2Dlod(HudCurSmp, float4(uv, 0, 0)).rgb - tex2Dlod(HudPrevSmp, float4(uv, 0, 0)).rgb);
    const float3 d2 = abs(tex2Dlod(HudCurSmp, float4(uv + px, 0, 0)).rgb - tex2Dlod(HudPrevSmp, float4(uv + px, 0, 0)).rgb);
    const float3 d = max(d0, max(d1, d2));
    return max(d.r, max(d.g, d.b)) <= HudTol;
}

// 1 where the frames agree now, else what it was, fading over three frames.
float PS_HudMask(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (SameInBothEyes(uv)) return 1.0;
    return max(tex2D(HudMaskOldSmp, uv).r - 0.34, 0.0);
}
float PS_HudMaskStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2D(HudMaskSmp, uv).r; }

bool IsHud(float2 uv)
{
    return HudByEyes && uv.y >= HudTop && uv.x >= 0.0 && uv.x <= 1.0 && tex2Dlod(HudMaskSmp, float4(uv, 0, 0)).r > 0.0;
}

// The frame as the game drew it, before the fog: what the next frame compares with.
float4 PS_HudCopy(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2D(FogColorSmp, uv); }
float4 PS_HudStore(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return tex2D(HudCurSmp, uv); }

// [render] distance_blur (vrcam): a pane of frosted glass standing DistBlurStart (world units) in front of the eye - Serg's fractal game's
// veil (AbyssVeil.shader). Nearer than the pane the picture is left as it is; behind it each pixel is spread over a radius that grows with
// its distance, squared (the eye reads the ratio of distances, not their difference), to DistBlurStrength x 2.5 % of the picture's height
// at DistBlurFull and beyond - a share of the height, so the same in either eye and at any size. No colour of its own: it spreads the light
// already there, after the fog, which keeps its look. A tap nearer than the pixel by more than 2 % is refused: a far wall's blur never takes
// in the near hill's colours, and the near edge stays sharp. Two passes, across into DistBlurTex, then down into the picture, 9 taps each.
// The void, our sky and the game's dome are not blurred (smooth already; their stars and moon stay sharp) but lend their light to the far
// ground beside them, so a far silhouette softens into the sky. The interface (the game's layer under UiMaskOn, the AFR HUD mask) is
// neither blurred nor taken in. Off: both passes return at once - left out altogether without ReShade (vr/fx_pass_keep.h).
uniform bool DistBlurOn < hidden = true; > = false;
uniform float DistBlurStart < hidden = true; > = 60.0;
uniform float DistBlurFull < hidden = true; > = 200.0;
uniform float DistBlurStrength < hidden = true; > = 0.4;
texture2D DistBlurTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
sampler2D DistBlurSmp { Texture = DistBlurTex; };
// A pixel's place for the blur, kept in DistBlurTex's alpha: 0 the interface (never blurred, never taken in); a drawn point at distance d
// d / (d + start) - 0.5 at the pane, one 8-bit step about 1.6 % of the distance there (finer than the 2 % a tap may be nearer by);
// 1 the void, the sky and the game's dome (infinitely far: taken in, not blurred).
float DistBlurKey(float2 uv, int eye)
{
    if (UiMaskOn && !UiMaskOff && tex2Dlod(GameLayerSmp, float4(uv, 0, 0)).a < 0.98) return 0.0;   // (DepthFog's mask: ui = 1 - a over 0.02)
    if (IsHud(uv)) return 0.0;
    const float d = DepthAt(UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv).x;
    if (d <= 1e-6 || DomeAt(uv, eye, d)) return 1.0;
    const float dist = NearPlane / d;
    return dist / (dist + max(DistBlurStart, 1.0));
}
// how far behind the pane, 0 .. 1 squared (AbyssVeil's "mud"); 0 for the interface and the void
float DistBlurMud(float k)
{
    if (k <= 0.0 || k >= 0.999) return 0.0;
    const float s = max(DistBlurStart, 1.0);
    const float dist = s * k / (1.0 - k);
    const float m = saturate((dist - s) / max(DistBlurFull - s, 1.0));
    return m * m;
}
// the key of a point 2 % nearer: taps under it are refused (AbyssVeil's slack, a share of the distance)
float DistBlurNearest(float k)
{
    const float s = max(DistBlurStart, 1.0);
    const float dist = 0.98 * s * k / max(1.0 - k, 1e-4);
    return dist / (dist + s);
}
// The 9 taps' weights (a Gaussian over the radius, the outermost at a quarter) - 4 a side, a quarter of the radius apart; the taps between
// pixels read two (linear filtering), so a radius of 20 pixels still reads as glass, not as a picture repeated.
static const float kDistBlurW[5] = {1.0, 0.88, 0.61, 0.32, 0.14};
float4 DistBlurAcross(float2 uv, int eye)
{
    if (!DistBlurOn || DepthWidth() < 16) discard;
    const float3 c = tex2Dlod(FogColorSmp, float4(uv, 0, 0)).rgb;
    const float k = DistBlurKey(uv, eye);
    const float r = DistBlurMud(k) * DistBlurStrength * 0.025 * BUFFER_HEIGHT;   // pixels
    if (r < 0.5) return float4(c, k);
    const float kMin = DistBlurNearest(k);
    float3 sum = c;
    float wsum = 1.0;
    [unroll] for (int i = 1; i <= 4; ++i)
        [unroll] for (int s = -1; s <= 1; s += 2) {
            const float2 at = saturate(uv + float2((float)(s * i) * r * 0.25 * BUFFER_RCP_WIDTH, 0.0));
            const float w = kDistBlurW[i] * step(kMin, DistBlurKey(at, eye));
            sum += tex2Dlod(FogColorSmp, float4(at, 0, 0)).rgb * w;
            wsum += w;
        }
    return float4(sum / wsum, k);
}
float3 DistBlurDown(float2 uv)
{
    if (!DistBlurOn || DepthWidth() < 16) discard;
    const float3 c = tex2Dlod(FogColorSmp, float4(uv, 0, 0)).rgb;
    const float4 m = tex2Dlod(DistBlurSmp, float4(uv, 0, 0));   // (the pixel's own texel: no filtering at its centre)
    const float mud = DistBlurMud(m.a);
    const float r = mud * DistBlurStrength * 0.025 * BUFFER_HEIGHT;
    if (r < 0.5) return c;
    const float kMin = DistBlurNearest(m.a);
    float3 sum = m.rgb;
    float wsum = 1.0;
    [unroll] for (int i = 1; i <= 4; ++i)
        [unroll] for (int s = -1; s <= 1; s += 2) {
            const float4 t = tex2Dlod(DistBlurSmp, float4(saturate(uv + float2(0.0, (float)(s * i) * r * 0.25 * BUFFER_RCP_HEIGHT)), 0, 0));
            const float w = kDistBlurW[i] * step(kMin, t.a);
            sum += t.rgb * w;
            wsum += w;
        }
    // arriving with the distance, and only once the radius is a pixel or more (AbyssVeil: a blur too small to see costs no sharpness)
    return lerp(c, sum / wsum, saturate(mud * 1.5) * smoothstep(0.5, 1.5, r));
}
float4 PS_DistBlurH(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DistBlurAcross(uv, 0); }
float4 PS_DistBlurHR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DistBlurAcross(uv, 1); }
float3 PS_DistBlurV(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return DistBlurDown(uv); }

// [render] foveated_blur (vrcam; the sums in shared/foveation_blur_math.h, tested there): foveated rendering's coarse pixels softened - the
// distance blur's glass above (its two passes, its 9 taps, its rule for the interface), but an effect of its own: its own texture, switch
// and strength, and the radius from how coarse the pixel's tile was shaded (the rate image's own rule, unleashed_foveation.h TileRate, with
// the region of the eye's last pass: the lens centre or the gaze), not from its distance. The block size (1, 2, 4) x strength x 1.5 pixels,
// faded in over the first 30 % past the sharp ellipse (no ring where the tiles start). After the distance blur: both on, the two add, as two
// panes one behind the other; the distance blur itself is untouched. Off: both passes left out (vr/fx_pass_keep.h).
uniform bool FovBlurOn < hidden = true; > = false;
uniform float FovBlurStrength < hidden = true; > = 0.7;
uniform float4 FovVp < hidden = true; > = float4(0.0, 0.0, 1.0, 1.0);      // the scene viewport, pixels: x, y, w, h
uniform float4 FovReg < hidden = true; > = float4(0.5, 0.5, 0.25, 0.25);   // the region: cx, cy, ax, ay (fractions of the viewport)
uniform float4 FovWin < hidden = true; > = float4(0.0, 1.0, 0.0, 1.0);     // the shown window: x0, x1, y0, y1
uniform float3 FovRate < hidden = true; > = float3(16.0, 2.0, 0.0);        // the tile, the periphery's block size, the never-shown part's (0 none)
texture2D FovBlurTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
sampler2D FovBlurSmp { Texture = FovBlurTex; };
// the block size of the tile under picture pixel p (TileRate)
float FovBlockAt(float2 p)
{
    const float tile = max(FovRate.x, 1.0);
    const float left = floor(p.x / tile) * tile, top = floor(p.y / tile) * tile, right = left + tile, bottom = top + tile;
    if (left >= FovVp.x + FovVp.z || top >= FovVp.y + FovVp.w || right <= FovVp.x || bottom <= FovVp.y) return 1.0;
    const float cx = FovVp.x + FovVp.z * FovReg.x, cy = FovVp.y + FovVp.w * FovReg.y;
    const float dx = max(max(left - cx, cx - right), 0.0) / (FovVp.z * 0.5), dy = max(max(top - cy, cy - bottom), 0.0) / (FovVp.w * 0.5);
    const float rx = 2.0 * FovReg.z, ry = 2.0 * FovReg.w;
    if ((dx / rx) * (dx / rx) + (dy / ry) * (dy / ry) <= 1.0) return 1.0;
    if (FovRate.z > 1.0 && (right <= FovVp.x + FovVp.z * FovWin.x || left >= FovVp.x + FovVp.z * FovWin.y ||
                            bottom <= FovVp.y + FovVp.w * FovWin.z || top >= FovVp.y + FovVp.w * FovWin.w)) return FovRate.z;
    return FovRate.y;
}
float FovBlurRadius(float2 uv)
{
    const float2 p = uv * float2(BUFFER_WIDTH, BUFFER_HEIGHT);
    const float b = FovBlockAt(p);
    if (b <= 1.0) return 0.0;
    const float cx = FovVp.x + FovVp.z * FovReg.x, cy = FovVp.y + FovVp.w * FovReg.y;
    const float dx = abs(p.x - cx) / (FovVp.z * 0.5) / (2.0 * FovReg.z), dy = abs(p.y - cy) / (FovVp.w * 0.5) / (2.0 * FovReg.w);
    return saturate(FovBlurStrength) * 1.5 * b * smoothstep(1.0, 1.3, sqrt(dx * dx + dy * dy));
}
// the interface (the game's layer under UiMaskOn, the AFR HUD mask): neither blurred nor taken in, as the distance blur's
bool FovBlurUi(float2 uv)
{
    return (UiMaskOn && !UiMaskOff && tex2Dlod(GameLayerSmp, float4(uv, 0, 0)).a < 0.98) || IsHud(uv);
}
// FovBlurTex's alpha: 0 the interface; else 0.5 + the radius / 32 (8 bits: an eighth of a pixel)
float4 FovBlurAcross(float2 uv)
{
    if (!FovBlurOn) discard;
    const float3 c = tex2Dlod(FogColorSmp, float4(uv, 0, 0)).rgb;
    if (FovBlurUi(uv)) return float4(c, 0.0);
    const float r = FovBlurRadius(uv);
    if (r < 0.5) return float4(c, 0.5);
    float3 sum = c;
    float wsum = 1.0;
    [unroll] for (int i = 1; i <= 4; ++i)
        [unroll] for (int s = -1; s <= 1; s += 2) {
            const float2 at = saturate(uv + float2((float)(s * i) * r * 0.25 * BUFFER_RCP_WIDTH, 0.0));
            const float w = FovBlurUi(at) ? 0.0 : kDistBlurW[i];
            sum += tex2Dlod(FogColorSmp, float4(at, 0, 0)).rgb * w;
            wsum += w;
        }
    return float4(sum / wsum, 0.5 + min(r, 15.9) / 32.0);
}
float3 FovBlurDown(float2 uv)
{
    if (!FovBlurOn) discard;
    const float3 c = tex2Dlod(FogColorSmp, float4(uv, 0, 0)).rgb;
    const float4 m = tex2Dlod(FovBlurSmp, float4(uv, 0, 0));
    if (m.a < 0.25) return c;   // the interface
    const float r = (m.a - 0.5) * 32.0;
    if (r < 0.5) return c;
    float3 sum = m.rgb;
    float wsum = 1.0;
    [unroll] for (int i = 1; i <= 4; ++i)
        [unroll] for (int s = -1; s <= 1; s += 2) {
            const float4 t = tex2Dlod(FovBlurSmp, float4(saturate(uv + float2(0.0, (float)(s * i) * r * 0.25 * BUFFER_RCP_HEIGHT)), 0, 0));
            const float w = kDistBlurW[i] * step(0.25, t.a);
            sum += t.rgb * w;
            wsum += w;
        }
    return lerp(c, sum / wsum, smoothstep(0.5, 1.5, r));
}
float4 PS_FovBlurH(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return FovBlurAcross(uv); }
float3 PS_FovBlurV(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return FovBlurDown(uv); }

// HUD pixels come from where the HUD was; where it left, the world beside it fills in.
float3 Hud(float2 uv, float shift)
{
    const float3 c = tex2D(FogColorSmp, uv).rgb;
    if (shift == 0.0 || uv.y < HudTop) return c;
    const float2 src = uv - float2(shift, 0.0);
    if (IsHud(src) || IsHud(uv)) return tex2D(FogColorSmp, src).rgb;
    return c;
}
float3 PS_Hud(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return OverlaysApart ? tex2D(FogColorSmp, uv).rgb : Hud(uv, HudShift); }
float3 PS_HudR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return OverlaysApart ? tex2D(FogColorSmp, uv).rgb : Hud(uv, -HudShift); }

// The game's toolbar and corner map drawn back at a size of their own, from
// above and from behind (D2R VR Settings > Interface: toolbar / map size in the
// picture). vrcam takes the piece out of the game's interface layer and binds
// its copy here: premultiplied colour, alpha = how much of the world shows
// through, the way the game's own last pass lays the layer over the world.
// After the fog, so neither gets fogged; moved apart per eye like the HUD.
uniform bool GameBarOn < hidden = true; > = false;
uniform float4 GameBarBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);   // uv: left, top, right, bottom
uniform float GameBarShift < hidden = true; > = 0.0;   // uv, the toolbar alone: + nearer, - farther (added to HudShift)
uniform bool GameMapOn < hidden = true; > = false;
uniform float4 GameMapBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float GameMapShift < hidden = true; > = 0.0;   // uv, the map alone: + nearer, - farther (F3 [hud_floor] map_near)
// [hud] npc_dialog_box_depth (vrcam vr/npc_box_place.h): an NPC's Talk / Trade / Cancel box cut out of the interface layer (its place emptied
// there) and drawn back here moved apart per eye - + nearer, - farther - alone: the toolbar, the map and the rest keep their own depth.
uniform bool GameTalkOn < hidden = true; > = false;
uniform float4 GameTalkBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);   // uv: left, top, right, bottom
uniform float GameTalkShift < hidden = true; > = 0.0;   // uv each eye: + nearer, - farther
// [hud] map_rotate_flat (vrcam vr/map_turn.h RoundOnScreen): the map drawn round about the hero, seen from above and turned so the camera's
// way is up. A screen point p: q = (p - Circle.xy) / Circle.zw (|q| > 1 outside: nothing), the share's uv = Hero + M q (M row-major 2 x 2).
uniform bool GameMapTurnOn < hidden = true; > = false;
uniform float4 GameMapTurnCircle < hidden = true; > = float4(0.0, 0.0, 1.0, 1.0);
uniform float2 GameMapTurnHero < hidden = true; > = float2(0.5, 0.5);
uniform float4 GameMapTurnM < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform bool GameMapTurnWhole < hidden = true; > = false;
// [hud] map_compass_flat (vrcam vr/map_turn.h CompassOnScreen): the VR map's compass strip over the turned map - its picture (xr.cpp
// PaintCompass: two revolutions side by side, 1536 x 96, the marker's wedge under it at 0,96 32 x 16; RGBA8, black see-through) uploaded by
// vrcam; GameCompassBox where on the screen (uv l, t, r, b), GameCompassCrop the window's left edge in it (uv; the window is a third wide).
uniform bool GameCompassOn < hidden = true; > = false;
uniform float4 GameCompassBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float GameCompassCrop < hidden = true; > = 0.0;
// [hud] map_compass_flat's look (vr/map_turn.h CompassStyle): 1 the strip, 2 thin (its letters and ticks only, see-through between), 3 a ring of
// letters inside the circle's rim, each where its way lies on the turned map - GameCompassBearing (radians, clockwise from the map's up) the
// way the camera looks. An older plugin sets neither: the strip.
uniform int GameCompassStyle < hidden = true; > = 1;
uniform float GameCompassBearing < hidden = true; > = 0.0;
texture2D GameCompassTex { Width = 1536; Height = 112; Format = RGBA8; };
sampler2D GameCompassSmp { Texture = GameCompassTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = LINEAR; MagFilter = LINEAR; };   // [hud] flat_map_zoom past level 0: not held to the circle - the whole map, turned
texture2D GameBarTex : D2R_GAME_BAR;
texture2D GameMapTex : D2R_GAME_MAP;
sampler2D GameBarSmp { Texture = GameBarTex; AddressU = CLAMP; AddressV = CLAMP; };
sampler2D GameMapSmp { Texture = GameMapTex; AddressU = CLAMP; AddressV = CLAMP; };
texture2D GameTalkTex : D2R_GAME_TALK;
sampler2D GameTalkSmp { Texture = GameTalkTex; AddressU = CLAMP; AddressV = CLAMP; };

// From above in stereo: the rest of the interface (labels over monsters, the
// target's name, chat) taken out whole and laid on a plane tilted like the
// ground, so a label near the bottom of the screen stands as near as its
// monster. Per eye the row y moves by LabelBase + LabelTilt y (uv; the top row
// stays where the game puts it, the bottom moves the most;
// left eye right = nearer). The toolbar's strip and the map's box (LabelKeep0/1,
// where they are in the game's picture) stay flat and move like the HUD.
// On the floor (VR F3, vrcam [hud_floor] labels_alpha) the same layer comes out
// where the game puts it (no base, no tilt) only to be faded: LabelAlpha - only
// while vrcam cannot fade the label boxes through the game's own code.
uniform bool LabelsOn < hidden = true; > = false;
uniform float LabelBase < hidden = true; > = 0.0;
// vrcam, native OpenXR, both eyes from one game frame with off-centre eyes ([openxr] runtime_fov=2, fov_override): the right eye's pass is the
// left one's replayed, so the game's interface layer is laid out for the LEFT eye's projection - in the right eye the same pixel is another
// direction. The right eye's layer moves by this much (uv; half the two eyes' off-axis terms apart, vrcam's projection shift) so each label
// is in the same direction in both eyes. 0 with centred eyes, by turns and in FlatVR: as before.
uniform float LabelAxisR < hidden = true; > = 0.0;
// vrcam, eyes by turns: the game lays its interface layer out for the eye DRAWN this frame - the left one, then the right one - so a label in it
// stands where that eye sees its thing, and shown by the same shifts every frame it jumped by its whole disparity between the frames each eye
// was drawn and made: doubled (the target's plate over a near NPC, 2026-10-26). The overlays' techniques know which eye laid it out (layerEye,
// GameLabels: the eye drawn's own, or the other one in the eye made's); this is the half-disparity at the thing's own depth (uv, the depth
// rule's at k = 1, vr/plate_look.h TurnsHalf) that takes that eye's layout off first - so each eye shows the same every frame, the eye
// drawn exactly where the game put it when the shift is the thing's own depth. 0 elsewhere (not by turns, no target): as before.
uniform float PlateTurnH < hidden = true; > = 0.0;
// vrcam: each eye's picture has its own layout of the interface in the main pass too - the pair's two passes each drawn by the game (the right one
// not replayed from the left's lists: [render] no_reshade, or the replay off), or eyes by turns without the overlays apart. A label or the plate
// then already stands where that eye sees its thing; shifted again by the per-eye shifts it was doubled (Serg, 2026-10-27, no ReShade: the
// plates over the monsters doubled). The main pass then takes that eye's layout off first (layerEye = the eye, PlateTurnH / LabelTurnH), as the
// overlays' techniques do by turns. False: as before (one layout for both eyes - the replay, FlatVR).
uniform bool LayerOwnEye < hidden = true; > = false;
uniform float LabelTilt < hidden = true; > = 0.0;
uniform float LabelAlpha < hidden = true; > = 1.0;
uniform float4 LabelKeep0 < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float4 LabelKeep1 < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
// vrcam [hud] monster_alpha: the name plate over the target monster (the game's
// MonsterHealth panel, uv box) faded as a whole - box, frame and name.
uniform float4 PlateBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float PlateAlpha < hidden = true; > = 1.0;
uniform float PlateScale < hidden = true; > = 1.0;   // vrcam [hud] monster_size: the plate larger or smaller about its middle
// First person (F4): the plate at its OWN depth - vrcam [hud] monster_near_body, uv, + nearer - not on the item labels' (LabelBase, labels_near_body: the item
// settings moved the bars over the monsters with them; Serg, 2026-10-17). PlateOwn false (the other views, the labels' tilted plane): the plate goes with the layer.
uniform bool PlateOwn < hidden = true; > = false;
uniform float PlateShift < hidden = true; > = 0.0;
// vrcam [hud] allies_x / allies_y: the corner with the allies' portraits (the mercenary, the party), uv, and where
// it goes (+y down); an empty box = in place
uniform float4 AlliesBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float2 AlliesOff < hidden = true; > = float2(0.0, 0.0);
// vrcam [hud] durability_*: the item-condition figure (the knight whose parts go red as the items wear; the game's HUDWarnings > DurabilityWarning), first person
// only: its box (uv), where it goes (+y down), its size about its middle, or gone. DurabilityOn false: in place, as the game draws it (vr/durability_figure.h)
uniform bool DurabilityOn < hidden = true; > = false;
uniform float4 DurabilityBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float2 DurabilityOff < hidden = true; > = float2(0.0, 0.0);
uniform float DurabilityScale < hidden = true; > = 1.0;
uniform bool DurabilityHide < hidden = true; > = false;

// First person (F4, vrcam [hud] labels_depth_body): each item label on the ground at its own item's depth -
// its box (uv, x0 y0 x1 y1, where the game drew it) and its shift per eye (uv, + nearer). The rest of the
// layer moves by LabelBase. LabelCount 0: none.
uniform int LabelCount < hidden = true; > = 0;
uniform float4 LabelBoxes[32] < hidden = true; >;
uniform float LabelShifts[32] < hidden = true; >;
uniform float LabelTurnH[32] < hidden = true; >;   // eyes by turns: each item label's half-disparity at its item's depth (as PlateTurnH)
// vrcam [hud] labels_own (vr/own_labels.h): in an item label's place OUR cell instead of the game's pixels - the name painted sharp at the size it
// has in this eye. LabelCells[i]: its texels in OwnLabelTex (uv l t r b; empty = not painted yet: the game's pixels); LabelOwnRects[i]: where it
// stands against the label's box (uv, before the label's shift: as tall as the box, its own width, the box's middle and bottom). The rest of the
// game's box is left empty. Premultiplied, alpha = cover.
uniform bool OwnLabelsOn < hidden = true; > = false;
uniform float4 LabelCells[32] < hidden = true; >;
uniform float4 LabelOwnRects[32] < hidden = true; >;
texture2D OwnLabelTex { Width = 1024; Height = 1024; Format = RGBA8; };
sampler2D OwnLabelSmp { Texture = OwnLabelTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = LINEAR; MagFilter = LINEAR; };
// vrcam [hud] monster_names_own / npc_names_own (vr/own_names.h): the texts of the plate over the target, and the hover names over NPCs and
// objects, painted by us, from the same atlas. PlateNameCells[i]: the
// cell's texels (uv l t r b); PlateNameRects[i]: where it stands in the layer (uv l t r b; the game's drawing of that text is skipped). Drawn over the
// bar in the plate's own branch - its depth, its size (monster_size x monster_far) and its opacity (monster_alpha) are the names' too.
uniform bool PlateNamesOn < hidden = true; > = false;
uniform int PlateNameCount < hidden = true; > = 0;
uniform float4 PlateNameCells[8] < hidden = true; >;
uniform float4 PlateNameRects[8] < hidden = true; >;
// Each name stands at its own depth, apart from the plate's (Serg, 0.205.9: "why beside the monsters, not over them" - the plate's own stereo depth put
// it nearer than its monster): PlateNameShift[i] its shift per eye (uv, + nearer; the target's depth for the plate's texts, as each item label at its
// item's - vr/plate_look.h DepthShift), PlateNameTurnH[i] its half-disparity eyes by turns, PlateNameAlpha[i] its opacity (monster_alpha for the plate's).
uniform float PlateNameShift[8] < hidden = true; >;
uniform float PlateNameTurnH[8] < hidden = true; >;
uniform float PlateNameAlpha[8] < hidden = true; >;
// ... and a name of the plate's over its monster's head in the world (vr/own_names.h HeadAnchor; Serg, 0.205.10: "not over the head, and it doubles"):
// PlateNameAt[i].xyz the point over the head relative to where the hands hang (world units - each eye projects it with its own camera, PhantomPixel,
// so both eyes meet at the monster), .w the line's height in pixels of the eye (0: not in the world - drawn where the game drew it, above);
// PlateNameLift[i] how far above that point the line's bottom stands (the name on top of its other lines).
uniform float4 PlateNameAt[8] < hidden = true; >;
uniform float PlateNameLift[8] < hidden = true; >;
// The game's plate (its bar) under our name over the head (Serg, 0.205.13: "the name moved up, the plate stayed down"): PlateAt.xyz the same point as our
// name's (relative to where the hands hang; each eye projects it), .w 1 = the plate's box is drawn with its middle that far under the point in each eye
// (its top margin the gap), its own place left empty; 0 = where the game hangs it, as before.
uniform float4 PlateAt < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
// ... w 2: the game's plate is not drawn at all - our own plate stands over the head (Serg, 0.205.13: "draw our own life bar"): the game's frame strip
// (PlateFrameCell, from the atlas) in PlateFrameRect and its red bar (PlateFillCell) in PlateFillRect up to PlateLife of its width - px about the
// point's pixel in each eye (PlateFrameAt.xyz, each eye projecting it; .w 1 on); the name on the bar and the other lines under it are PlateNameAt's.
uniform float4 PlateFrameAt < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float4 PlateFrameRect < hidden = true; >;
uniform float4 PlateFrameCell < hidden = true; >;
uniform float4 PlateFillRect < hidden = true; >;
uniform float4 PlateFillCell < hidden = true; >;
uniform float PlateLife < hidden = true; > = 1.0;

bool InBox(float2 uv, float4 box) { return uv.x >= box.x && uv.y >= box.y && uv.x < box.z && uv.y < box.w; }
// The interface's pixel l (premultiplied, a = how much of the world shows) with our names over it, each at its own depth (ownnames::Over).
// uv: this eye's pixel in the layer's frame (GameLabels' own, before any shift).
float4 PlateNamesOver(float4 l, float2 uv, float eyeSign, float layerEye)
{
    [loop] for (int i = 0; i < PlateNameCount; ++i)
    {
        if (PlateNameAt[i].w > 0.0) continue;   // (over its monster's head in the world: PlateNamesInWorld)
        const float2 s = uv - float2(eyeSign * PlateNameShift[i] - layerEye * PlateNameTurnH[i], 0.0);
        const float4 r = PlateNameRects[i];
        if (InBox(s, r))
        {
            const float2 t = (s - r.xy) / max(r.zw - r.xy, 1e-6);
            const float4 c = tex2Dlod(OwnLabelSmp, float4(lerp(PlateNameCells[i].xy, PlateNameCells[i].zw, t), 0, 0)) * saturate(PlateNameAlpha[i]);
            const float k = 1.0 - saturate(c.a);
            l = float4(c.rgb + l.rgb * k, saturate(l.a) * k);
        }
    }
    return l;
}
bool Kept(float2 uv) { return InBox(uv, LabelKeep0) || InBox(uv, LabelKeep1); }
// an item label drawn at its own depth: the layer's pixel there is not drawn again with the rest
bool InItemLabel(float2 src)
{
    [loop] for (int i = 0; i < LabelCount; ++i)
        if (InBox(src, LabelBoxes[i])) return true;
    return false;
}

// A label's pixel faded by LabelAlpha: its cover (1 - a) is cut, the more the darker
// the colour under it - the boxes ({0,0,0,0.6} in the game) fade, the names keep
// their cover and colour. The colour, premultiplied, stays: the box adds none.
float4 FadedLabel(float4 l)
{
    const float cover = 1.0 - saturate(l.a);
    const float lit = max(l.r, max(l.g, l.b)) / max(cover, 1e-3);   // the colour under the cover
    const float k = lerp(LabelAlpha, 1.0, smoothstep(0.1, 0.3, lit));
    return float4(l.rgb, 1.0 - cover * k);
}

// Those points are relative to where the hands hang (between the eyes); this is each eye's
// camera from there, taken off before projecting - without it both eyes saw the lines from
// the middle, with no parallax, and they floated far behind the hand (2026-10-06).
uniform float3 PhantomEye0 < hidden = true; > = float3(0.0, 0.0, 0.0);
uniform float3 PhantomEye1 < hidden = true; > = float3(0.0, 0.0, 0.0);

// A point relative to the eye -> its pixel; z < 0 behind the eye.
float3 PhantomPixel(float3 v, int eye)
{
    const float3 R = eye == 0 ? CamRight0 : CamRight1, U = eye == 0 ? CamUp0 : CamUp1, B = eye == 0 ? CamBack0 : CamBack1;
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    v -= eye == 0 ? PhantomEye0 : PhantomEye1;
    const float3 c = float3(dot(v, R), dot(v, U), dot(v, B));
    const float w = max(-c.z, 1e-4);
    const float2 ndc = float2(c.x / w * sp.x - sp.z, c.y / w * sp.y - sp.w);
    return float3((ndc.x * 0.5 + 0.5) * BUFFER_WIDTH, (0.5 - ndc.y * 0.5) * BUFFER_HEIGHT, -c.z);
}
// How far ahead of this eye a point is (world units; < 0 behind it).
float PhantomAhead(float3 v, int eye)
{
    v -= eye == 0 ? PhantomEye0 : PhantomEye1;
    return -dot(v, eye == 0 ? CamBack0 : CamBack1);
}
// layerEye: the eye the layer was laid out for, eyes by turns (+1 the left, -1 the right; the overlays' techniques); 0: the same layer for both
float4 GameLabelsLayer(float2 uvIn, float eyeSign, float layerEye)
{
    const float2 uv = uvIn - float2(eyeSign < 0.0 ? LabelAxisR : 0.0, 0.0);   // (the right eye, off-centre: the layer laid out for the left eye's projection)
    const float2 flat = uv - float2(eyeSign * HudShift, 0.0);
    if (Kept(flat)) return tex2Dlod(GameLayerSmp, float4(flat, 0, 0));
    [loop] for (int i = 0; i < LabelCount; ++i)   // the item labels, each at its item's depth
    {
        const float2 s = uv - float2(eyeSign * LabelShifts[i] - layerEye * LabelTurnH[i], 0.0);
        [branch] if (OwnLabelsOn && LabelCells[i].z > LabelCells[i].x)   // ours in its place (vr/own_labels.h)
        {
            const float4 r = LabelOwnRects[i];
            if (InBox(s, r))
            {
                const float2 t = (s - r.xy) / max(r.zw - r.xy, 1e-6);
                const float4 c = tex2Dlod(OwnLabelSmp, float4(lerp(LabelCells[i].xy, LabelCells[i].zw, t), 0, 0));
                float4 ol = float4(c.rgb, 1.0 - saturate(c.a));
                if (LabelAlpha < 0.999) ol = FadedLabel(ol);
                return ol;
            }
            if (InBox(s, LabelBoxes[i])) return float4(0.0, 0.0, 0.0, 1.0);   // the game's own label under ours: not shown
            continue;
        }
        if (InBox(s, LabelBoxes[i]))
        {
            float4 il = tex2Dlod(GameLayerSmp, float4(s, 0, 0));
            if (LabelAlpha < 0.999) il = FadedLabel(il);
            return il;
        }
    }
    const float2 src = uv - float2(eyeSign * (LabelBase + LabelTilt * uv.y), 0.0);
    [branch] if (DurabilityOn && DurabilityBox.z > DurabilityBox.x && !DurabilityHide)   // the item-condition figure where it was moved to, over whatever else is there (vr/durability_figure.h MovedFigure)
    {
        const float2 dc = 0.5 * (DurabilityBox.xy + DurabilityBox.zw);
        const float2 dq = dc + ((src - DurabilityOff) - dc) / max(DurabilityScale, 0.05);   // the figure's own pixel shown here
        if (InBox(dq, DurabilityBox)) return tex2Dlod(GameLayerSmp, float4(dq, 0, 0));
    }
    [branch] if (PlateOwn && PlateBox.z > PlateBox.x)   // the plate at its own depth, sized and faded: none of the labels' shift (vr/plate_look.h LayerPixel)
    {
        const float2 c = 0.5 * (PlateBox.xy + PlateBox.zw);
        float2 ps = c + ((uv - float2(eyeSign * PlateShift - layerEye * PlateTurnH, 0.0)) - c) / PlateScale;   // the plate's own pixel shown here
        [branch] if (PlateAt.w > 0.5)   // under our name over the head: each eye projects the point and hangs the plate's middle under it
        {
            const float3 at = PhantomPixel(PlateAt.xyz, eyeSign > 0.0 ? 0 : 1);
            if (at.z > 0.05)
            {
                const float2 target = float2(at.x / BUFFER_WIDTH, at.y / BUFFER_HEIGHT + 0.5 * (PlateBox.w - PlateBox.y) * PlateScale);
                ps = c + (uvIn - target) / PlateScale;
            }
        }
        if (PlateAt.w < 1.5 && InBox(ps, PlateBox))   // (w 2: our own plate stands over the head - the game's is not drawn)
        {
            const float4 p = tex2Dlod(GameLayerSmp, float4(ps, 0, 0));
            return float4(p.rgb * PlateAlpha, 1.0 - (1.0 - saturate(p.a)) * PlateAlpha);
        }
    }
    if (src.x < 0.0 || src.x > 1.0 || Kept(src) || InItemLabel(src)) return float4(0.0, 0.0, 0.0, 1.0);
    if (DurabilityOn && InBox(src, DurabilityBox)) return float4(0.0, 0.0, 0.0, 1.0);   // the item-condition figure's old place, left empty (OldPlaceEmpty)
    [branch] if (PlateOwn && PlateBox.z > PlateBox.x)
    {
        if (InBox(src, PlateBox)) return float4(0.0, 0.0, 0.0, 1.0);   // its place on the labels' plane, left empty
    }
    else if (abs(PlateScale - 1.0) > 0.005 && PlateBox.z > PlateBox.x)
    {
        const float2 c = 0.5 * (PlateBox.xy + PlateBox.zw);
        const float2 ps = c + (src - c) / PlateScale;   // the plate's own pixel shown here
        if (InBox(ps, PlateBox))
        {
            const float4 p = tex2Dlod(GameLayerSmp, float4(ps, 0, 0));
            return float4(p.rgb * PlateAlpha, 1.0 - (1.0 - saturate(p.a)) * PlateAlpha);
        }
        if (InBox(src, PlateBox)) return float4(0.0, 0.0, 0.0, 1.0);   // its old place, left empty
    }
    [branch] if (AlliesBox.z > AlliesBox.x)   // the allies' portraits elsewhere; the plate, the labels, the kept pieces stay
    {
        const float2 ap = src - AlliesOff;
        if (InBox(ap, AlliesBox) && !InBox(ap, PlateBox) && !InItemLabel(ap) && !Kept(ap)) return tex2Dlod(GameLayerSmp, float4(ap, 0, 0));
        if (InBox(src, AlliesBox) && !InBox(src, PlateBox)) return float4(0.0, 0.0, 0.0, 1.0);   // their old place, left empty
    }
    float4 l = tex2Dlod(GameLayerSmp, float4(src, 0, 0));
    if (LabelAlpha < 0.999) l = FadedLabel(l);
    if (!PlateOwn && PlateAlpha < 0.999 && InBox(src, PlateBox)) l = float4(l.rgb * PlateAlpha, 1.0 - (1.0 - saturate(l.a)) * PlateAlpha);
    return l;
}
// Our names over their monsters' heads in the world: each eye projects the point (PhantomPixel) and draws the line about it.
float4 PlateNamesInWorld(float4 l, float2 uv, float eyeSign)
{
    const int eye = eyeSign > 0.0 ? 0 : 1;
    const float2 p = uv * float2(BUFFER_WIDTH, BUFFER_HEIGHT);
    [branch] if (PlateFrameAt.w > 0.5)   // our plate: the frame, then the red bar as long as the life (the names come over it, below)
    {
        const float3 pa = PhantomPixel(PlateFrameAt.xyz, eye);
        if (pa.z > 0.05)
        {
            const float2 q = p - pa.xy;
            if (InBox(q, PlateFrameRect))
            {
                const float2 t = (q - PlateFrameRect.xy) / max(PlateFrameRect.zw - PlateFrameRect.xy, 1e-3);
                const float4 c = tex2Dlod(OwnLabelSmp, float4(lerp(PlateFrameCell.xy, PlateFrameCell.zw, t), 0, 0));
                const float k = 1.0 - saturate(c.a);
                l = float4(c.rgb + l.rgb * k, saturate(l.a) * k);
            }
            if (InBox(q, PlateFillRect))
            {
                const float2 t = (q - PlateFillRect.xy) / max(PlateFillRect.zw - PlateFillRect.xy, 1e-3);
                if (t.x < PlateLife)
                {
                    const float4 c = tex2Dlod(OwnLabelSmp, float4(lerp(PlateFillCell.xy, PlateFillCell.zw, float2(0.5, t.y)), 0, 0));
                    const float k = 1.0 - saturate(c.a);
                    l = float4(c.rgb + l.rgb * k, saturate(l.a) * k);
                }
            }
        }
    }
    [loop] for (int i = 0; i < PlateNameCount; ++i)
    {
        const float h = PlateNameAt[i].w;
        if (h <= 0.0) continue;
        const float3 at = PhantomPixel(PlateNameAt[i].xyz, eye);
        if (at.z <= 0.05) continue;
        const float4 cell = PlateNameCells[i];
        const float w = h * (cell.z - cell.x) / max(cell.w - cell.y, 1e-6);   // (the atlas is square: its texels' shape is the cell's)
        const float2 lo = float2(at.x - 0.5 * w, at.y - PlateNameLift[i] - h);
        const float2 t = (p - lo) / float2(w, h);
        if (t.x < 0.0 || t.y < 0.0 || t.x >= 1.0 || t.y >= 1.0) continue;
        const float4 c = tex2Dlod(OwnLabelSmp, float4(lerp(cell.xy, cell.zw, t), 0, 0)) * saturate(PlateNameAlpha[i]);
        const float k = 1.0 - saturate(c.a);
        l = float4(c.rgb + l.rgb * k, saturate(l.a) * k);
    }
    return l;
}
// The interface layer as each eye shows it, with our names over monsters and NPCs on top (vr/own_names.h), each at its own depth.
float4 GameLabels(float2 uvIn, float eyeSign, float layerEye)
{
    float4 l = GameLabelsLayer(uvIn, eyeSign, layerEye);
    [branch] if (PlateNamesOn)
    {
        l = PlateNamesOver(l, uvIn - float2(eyeSign < 0.0 ? LabelAxisR : 0.0, 0.0), eyeSign, layerEye);
        l = PlateNamesInWorld(l, uvIn, eyeSign);
    }
    return l;
}

// The interface's own bright pixels (names, numbers, icons) in this frame's layer -
// out (LabelsOn) or left in the picture (UiMaskOn) - for the floor's key (TableKey),
// which must never take them for the void. A box alone is dark: not one of them.
bool InterfaceLit(float2 uv, float eyeSign)
{
    if (!LabelsOn && !UiMaskOn) return false;
    float4 l = tex2Dlod(GameLayerSmp, float4(uv, 0, 0));
    if (LabelsOn) l = GameLabels(uv, eyeSign, 0.0);
    return l.a < 0.5 && max(l.r, max(l.g, l.b)) > 0.04;
}

float4 GamePiece(sampler2D s, float4 box, float2 uv)
{
    const float2 t = (uv - box.xy) / (box.zw - box.xy);
    if (t.x < 0.0 || t.y < 0.0 || t.x > 1.0 || t.y > 1.0) return float4(0.0, 0.0, 0.0, 1.0);
    return tex2Dlod(s, float4(t, 0, 0));
}

// [hud] map_rotate_flat: the map's piece round and turned; its last 3 % of the radius fades out (premultiplied: colour and cover alike).
float4 GameMapRound(float2 uv)
{
    const float2 q = (uv - GameMapTurnCircle.xy) / GameMapTurnCircle.zw;
    const float r2 = dot(q, q);
    if (r2 > 1.0 && !GameMapTurnWhole) return float4(0.0, 0.0, 0.0, 1.0);
    const float2 t = GameMapTurnHero + float2(dot(GameMapTurnM.xy, q), dot(GameMapTurnM.zw, q));
    if (t.x < 0.0 || t.y < 0.0 || t.x > 1.0 || t.y > 1.0) return float4(0.0, 0.0, 0.0, 1.0);
    const float4 c = tex2Dlod(GameMapSmp, float4(t, 0, 0));
    const float k = GameMapTurnWhole ? 1.0 : saturate((1.0 - sqrt(r2)) / 0.03);   // (out of the circle: no rim, the map's own edge)
    return float4(c.rgb * k, 1.0 - (1.0 - c.a) * k);
}

// [hud] map_compass_flat: the strip's window at GameCompassBox, the marker's gold wedge over its middle at its top edge (premultiplied; alpha
// the world through).
// The strip's painted background (xr.cpp PaintCompass: RGB 17 16 14, its rims darker gold) is keyed out for the thin strip and the ring: a
// texel's cover from how bright it is over that background, a dark halo round the letters so they read over the map.
float CompassInk(float4 s) { return saturate((max(s.r, max(s.g, s.b)) - 0.16) / 0.30); }
float4 CompassKeyed(float2 at, float2 texel)
{
    const float4 s = tex2Dlod(GameCompassSmp, float4(at, 0, 0));
    const float ink = CompassInk(s);
    float halo = ink;
    halo = max(halo, CompassInk(tex2Dlod(GameCompassSmp, float4(at + float2(texel.x, 0.0), 0, 0))));
    halo = max(halo, CompassInk(tex2Dlod(GameCompassSmp, float4(at - float2(texel.x, 0.0), 0, 0))));
    halo = max(halo, CompassInk(tex2Dlod(GameCompassSmp, float4(at + float2(0.0, texel.y), 0, 0))));
    halo = max(halo, CompassInk(tex2Dlod(GameCompassSmp, float4(at - float2(0.0, texel.y), 0, 0))));
    const float cover = max(ink, 0.75 * halo);
    return float4(s.rgb * ink, 1.0 - cover);   // (the halo black: no colour of its own)
}
float4 GameCompass(float2 uv)
{
    const float2 texel = float2(2.5 / 1536.0, 2.5 / 112.0);
    [branch] if (GameCompassStyle == 3)
    {   // the ring: eight labels round the circle, each the strip's own label (its column 256 + 128 i, rows 20 .. 61) at a size of the radius
        const float2 q = (uv - GameMapTurnCircle.xy) / GameMapTurnCircle.zw;
        if (dot(q, q) > 1.0) return float4(0.0, 0.0, 0.0, 1.0);
        const float px = 0.16 / 41.0;   // q units per strip texel: a label's 41 rows 0.16 of the radius
        [loop] for (int i = 0; i < 8; ++i)
        {
            const float a = i * 0.785398163 - GameCompassBearing;
            const float2 d = (q - 0.84 * float2(sin(a), -cos(a))) / px;   // strip texels from the label's middle
            if (abs(d.x) < 44.0 && abs(d.y) < 21.0)
            {
                const float4 c = CompassKeyed(float2((256.0 + 128.0 * i + d.x) / 1536.0, (40.5 + d.y) / 112.0), texel);
                if (c.a < 0.999) return c;
            }
        }
        return float4(0.0, 0.0, 0.0, 1.0);
    }
    const float2 t = (uv - GameCompassBox.xy) / (GameCompassBox.zw - GameCompassBox.xy);
    if (t.x < 0.0 || t.y < 0.0 || t.x > 1.0 || t.y > 1.0) return float4(0.0, 0.0, 0.0, 1.0);
    [branch] if (GameCompassStyle == 2)
    {   // thin: the strip's rows 18 .. 88 (its letters and ticks), keyed; the marker a small gold wedge over the middle
        const float mw = 20.0 / 512.0, mh = 10.0 / 70.0;
        if (abs(t.x - 0.5) < 0.5 * mw * (1.0 - t.y / mh) && t.y < mh) return float4(0.95, 0.80, 0.47, 0.0);
        return CompassKeyed(float2(GameCompassCrop + t.x * (512.0 / 1536.0), (18.0 + t.y * 70.0) / 112.0), texel);
    }
    const float mw = 32.0 / 512.0, mh = 16.0 / 96.0;   // the marker: its share of the window's width and the strip's height
    if (abs(t.x - 0.5) < 0.5 * mw && t.y < mh)
    {
        const float4 m = tex2Dlod(GameCompassSmp, float4((t.x - 0.5 + 0.5 * mw) / mw * (32.0 / 1536.0), (96.0 + t.y / mh * 16.0) / 112.0, 0, 0));
        if (m.a > 0.5) return float4(m.rgb, 0.0);
    }
    const float4 s = tex2Dlod(GameCompassSmp, float4(GameCompassCrop + t.x * (512.0 / 1536.0), t.y * (96.0 / 112.0), 0, 0));
    return float4(s.rgb, 1.0 - s.a);
}

// [hud] swing_timer (vrcam vr/swing_timer_wire.h Monitor): the attack's ring in the middle of the screen (or its bar at the top) and its outcome, the
// monitor's F2 / F3 - its picture (vr/swing_timer_paint.cpp, premultiplied; vrcam uploads it when it changes) at SwingBox (uv l, t, r, b).
uniform bool SwingOn < hidden = true; > = false;
uniform float4 SwingBox < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
texture2D SwingTex { Width = 384; Height = 192; Format = RGBA8; };
sampler2D SwingSmp { Texture = SwingTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = LINEAR; MagFilter = LINEAR; };
float4 SwingTimer(float2 uv)
{
    const float2 t = (uv - SwingBox.xy) / (SwingBox.zw - SwingBox.xy);
    if (t.x < 0.0 || t.y < 0.0 || t.x > 1.0 || t.y > 1.0) return float4(0.0, 0.0, 0.0, 1.0);
    const float4 s = tex2Dlod(SwingSmp, float4(t, 0, 0));
    return float4(s.rgb, 1.0 - s.a);
}

// The toolbar and the map drawn back, as one premultiplied layer (alpha = the world through).
// GameBarBox may be anywhere on the screen: [hud_*] bar_x / bar_y move it.
float4 GamePieces(float2 uvIn, float eyeSign)
{
    const float2 uv = uvIn - float2(eyeSign < 0.0 ? LabelAxisR : 0.0, 0.0);   // (as GameLabels)
    const float2 src = uv - float2(eyeSign * HudShift, 0.0);
    float4 p = float4(0.0, 0.0, 0.0, 1.0);
    [branch] if (GameBarOn) p = GamePiece(GameBarSmp, GameBarBox, src - float2(eyeSign * GameBarShift, 0.0));
    [branch] if (GameMapOn)
    {
        const float2 at = src - float2(eyeSign * GameMapShift, 0.0);
        const float4 m = GameMapTurnOn ? GameMapRound(at) : GamePiece(GameMapSmp, GameMapBox, at);   // the map over the toolbar where they meet
        p = float4(m.rgb + p.rgb * m.a, p.a * m.a);
        [branch] if (GameMapTurnOn && GameCompassOn)
        {
            const float4 c = GameCompass(at);   // the compass over the map
            p = float4(c.rgb + p.rgb * c.a, p.a * c.a);
        }
    }
    [branch] if (GameTalkOn)
    {   // [hud] npc_dialog_box_depth: the NPC's talk box over the toolbar and the map, at its own depth
        const float4 t = GamePiece(GameTalkSmp, GameTalkBox, src - float2(eyeSign * GameTalkShift, 0.0));
        p = float4(t.rgb + p.rgb * t.a, p.a * t.a);
    }
    [branch] if (SwingOn)
    {
        const float4 s = SwingTimer(uvIn);   // the swing timer over the rest, where vrcam put it (the monitor's one picture: no eye's shift)
        p = float4(s.rgb + p.rgb * s.a, p.a * s.a);
    }
    return p;
}

// eyeSign: +1 the left eye (moves right = nearer), -1 the right one
float3 GameHud(float2 uv, float eyeSign, float layerEye)
{
    float3 c = tex2D(FogColorSmp, uv).rgb;
    [branch] if (LabelsOn)
    {
        const float4 l = GameLabels(uv, eyeSign, layerEye);
        c = c * saturate(l.a) + l.rgb;
    }
    const float4 p = GamePieces(uv, eyeSign);
    return c * saturate(p.a) + p.rgb;
}
// vrcam [debug] phantom_ray: the crossbow's shot line (where the bolt goes and the left
// hand takes it), from the hand 1.5 m on, as a red line - the model must lie on it.
// The ends are relative to the eyes' middle, in the world; each eye projects them.
uniform bool PhantomOn < hidden = true; > = false;
uniform float3 PhantomA < hidden = true; > = float3(0.0, 0.0, 0.0);
uniform float3 PhantomB < hidden = true; > = float3(0.0, 0.0, 1.0);
// and the crossbow bone's own axes from its origin: X green, Y blue, Z yellow
uniform bool BoneOn < hidden = true; > = false;
uniform float3 BoneO < hidden = true; > = float3(0.0, 0.0, 0.0);
uniform float3 BoneX < hidden = true; > = float3(1.0, 0.0, 0.0);
uniform float3 BoneY < hidden = true; > = float3(0.0, 1.0, 0.0);
uniform float3 BoneZ < hidden = true; > = float3(0.0, 0.0, 1.0);
float3 Segment(float3 c, float2 p, float3 a3, float3 b3, int eye, float3 col)
{
    // A segment running past the eye is cut where it passes it, not dropped whole: a long
    // grab line along an axe went behind the camera and was never drawn (2026-10-06).
    const float near = 0.05, za = PhantomAhead(a3, eye), zb = PhantomAhead(b3, eye);
    if (za <= near && zb <= near) return c;
    if (za < near) a3 = lerp(a3, b3, (near - za) / (zb - za));
    if (zb < near) b3 = lerp(b3, a3, (near - zb) / (za - zb));
    const float3 a = PhantomPixel(a3, eye), b = PhantomPixel(b3, eye);
    if (a.z <= 0.01 || b.z <= 0.01) return c;
    const float2 ab = b.xy - a.xy;
    const float t = saturate(dot(p - a.xy, ab) / max(dot(ab, ab), 1e-4));
    const float d = length(p - (a.xy + ab * t));
    return lerp(c, col, 1.0 - smoothstep(1.0, 2.5, d));
}
// vrcam [debug] bow_vectors: the bow draw's vectors (vr/bow_touch.h MakeVectors) - up to 4 segments (A, B, colour) and 6 balls
// (centre + radius, colour + fill), the same frame as the lines above. A ball is a ring at its projected radius, and its
// inside tinted by `fill`: the touch sphere is a big faint one, the hands and the string's points small solid ones.
uniform bool DbgOn < hidden = true; > = false;
uniform float DbgSegN < hidden = true; > = 0.0;
uniform float4 DbgSegA[4] < hidden = true; >;
uniform float4 DbgSegB[4] < hidden = true; >;
uniform float4 DbgSegC[4] < hidden = true; >;
uniform float DbgBallN < hidden = true; > = 0.0;
uniform float4 DbgBall[6] < hidden = true; >;
uniform float4 DbgBallC[6] < hidden = true; >;
float3 Ball(float3 c, float2 p, float3 centre, float radius, float3 col, float fill, int eye)
{
    const float ahead = PhantomAhead(centre, eye);
    if (ahead <= 0.05) return c;
    const float3 mid = PhantomPixel(centre, eye);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float rpx = max(radius / ahead * sp.x * 0.5 * BUFFER_WIDTH, 2.0);   // the projected radius, pixels
    const float d = length(p - mid.xy);
    const float ring = 1.0 - smoothstep(1.0, 2.5, abs(d - rpx));
    const float inside = fill * (1.0 - smoothstep(rpx - 1.0, rpx, d));
    return lerp(c, col, saturate(max(ring, inside)));
}
// vrcam [debug] melee_boxes: the capsules hit by touch tests (vr/melee_boxes.h), see-through and rimmed. Each one runs from
// HitboxA.xyz to HitboxB.xyz, HitboxA.w its radius, HitboxB.w its colour: 0 the blade (cyan), 1 a monster (yellow), 2 a monster the
// touch was accepted on, the game's attack key pressed (red), 3 the same by the Direct hit route (magenta), 4 a monster the game's
// own checks refuse (pale), 5 the second blade when a weapon is held in each hand (teal), 6 a blade (either) while a contact would
// count - moving at or above [gameplay] melee_min_speed in a stroke (green), 7 a ball where that speed was reached in a swing (white),
// 8 a ball where the blade fell below it again (orange), 9 / 10 a piece of the tip's trail where a contact would not / would count
// (cyan / green, thin), 11 a skill trigger's own capsule (vr/skill_triggers.h, [debug] skill_triggers: the left shield's, violet; green - kind 6 - while a bash would count),
// 12 a limb of a monster's own skeleton ([weight] monster_bodies, vr/monster_bodies.h Pack: pink), 13 a monster that kept the game's capsule - its skeleton not read (blue),
// 14 the body the weapon is on now (white),
// 16 and up the strike rules' colours (vr/melee_boxes.h TouchKind, kind = 16 + 4 * colour + style: the colour 0 blue - not toward the monster, 1 amber - a swing too small or too slow, 2 grey - not
// the head, 3 green - counts, 4 red - not toward the monster (the default; blue - colour 0 - with [debug] melee_direction_red=0); the style 0 a solid ball, 1 a see-through capsule, 2 a thin tube). World units relative to where the hands
// hang, like the lines above; each eye takes them from its own
// camera. HitboxOn = false (the default) leaves the picture exactly as it was.
uniform bool HitboxOn < hidden = true; > = false;
uniform int HitboxCount < hidden = true; > = 0;
uniform float4 HitboxA[96] < hidden = true; >;
uniform float4 HitboxB[96] < hidden = true; >;

// The ray through this pixel from this eye: PhantomPixel undone.
float3 PixelRayDir(float2 p, int eye)
{
    const float3 R = eye == 0 ? CamRight0 : CamRight1, U = eye == 0 ? CamUp0 : CamUp1, B = eye == 0 ? CamBack0 : CamBack1;
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float2 ndc = float2(p.x / BUFFER_WIDTH * 2.0 - 1.0, 1.0 - p.y / BUFFER_HEIGHT * 2.0);
    return normalize(R * ((ndc.x + sp.z) / sp.x) + U * ((ndc.y + sp.w) / sp.y) - B);
}
// A ray against a capsule (Inigo Quilez's): how far along it, < 0 none.
float CapsuleHit(float3 ro, float3 rd, float3 pa, float3 pb, float r)
{
    const float3 ba = pb - pa, oa = ro - pa;
    const float baba = dot(ba, ba), bard = dot(ba, rd), baoa = dot(ba, oa), rdoa = dot(rd, oa), oaoa = dot(oa, oa);
    const float a = baba - bard * bard, b = baba * rdoa - baoa * bard, c = baba * oaoa - baoa * baoa - r * r * baba;
    float h = b * b - a * c;
    if (h >= 0.0 && abs(a) > 1e-8)
    {
        const float t = (-b - sqrt(h)) / a;
        const float y = baoa + t * bard;
        if (y > 0.0 && y < baba) return t;
        const float3 oc = y <= 0.0 ? oa : ro - pb;
        const float b2 = dot(rd, oc), c2 = dot(oc, oc) - r * r;
        h = b2 * b2 - c2;
        if (h > 0.0) return -b2 - sqrt(h);
    }
    return -1.0;
}
float3 Hitboxes(float3 c, float2 p, int eye)
{
    const float3 ro = eye == 0 ? PhantomEye0 : PhantomEye1, rd = PixelRayDir(p, eye);
    [loop] for (int i = 0; i < min(HitboxCount, 96); ++i)
    {
        const float3 a = HitboxA[i].xyz, b = HitboxB[i].xyz;
        const float r = HitboxA[i].w, kind = HitboxB[i].w;
        const float t = CapsuleHit(ro, rd, a, b, r);
        if (t <= 0.0) continue;
        const float3 q = ro + rd * t, ab = b - a;
        const float k = saturate(dot(q - a, ab) / max(dot(ab, ab), 1e-6));
        const float3 n = normalize(q - (a + ab * k));
        const float rim = 1.0 - abs(dot(n, rd));
        float3 col = kind < 0.5 ? float3(0.1, 0.9, 1.0) : kind < 1.5 ? float3(1.0, 0.85, 0.1) : kind < 2.5 ? float3(1.0, 0.1, 0.05)
                   : kind < 3.5 ? float3(1.0, 0.1, 0.9) : kind < 4.5 ? float3(0.75, 0.8, 0.9) : kind < 5.5 ? float3(0.2, 1.0, 0.6)
                   : kind < 6.5 ? float3(0.15, 1.0, 0.15) : kind < 7.5 ? float3(1.0, 1.0, 1.0) : kind < 8.5 ? float3(1.0, 0.5, 0.0)
                   : kind < 9.5 ? float3(0.1, 0.9, 1.0) : kind < 10.5 ? float3(0.15, 1.0, 0.15) : kind < 11.5 ? float3(0.6, 0.35, 1.0)
                   : kind < 12.5 ? float3(1.0, 0.4, 0.7) : kind < 13.5 ? float3(0.25, 0.45, 1.0) : float3(1.0, 1.0, 1.0);
        float alpha = kind > 1.5 && kind < 3.5 ? 0.45 : kind > 3.5 && kind < 4.5 ? 0.3 : kind > 5.5 && kind < 6.5 ? 0.35 : kind > 6.5 && kind < 8.5 ? 0.85
                    : kind > 8.5 && kind < 9.5 ? 0.3 : kind > 9.5 && kind < 10.5 ? 0.6 : kind > 11.5 && kind < 13.5 ? 0.22 : kind > 13.5 && kind < 14.5 ? 0.5 : 0.15;
        if (kind > 15.5)   // the strike rules' colours (vr/melee_boxes.h TouchKind): kind = 16 + 4 * colour + style
        {
            const float cs = kind - 16.0 + 0.5;
            const float ci = floor(cs / 4.0);
            const float st = floor(cs - ci * 4.0);
            col = ci < 0.5 ? float3(0.15, 0.3, 1.0) : ci < 1.5 ? float3(1.0, 0.72, 0.1) : ci < 2.5 ? float3(0.7, 0.7, 0.7) : ci < 3.5 ? float3(0.15, 1.0, 0.15) : ci < 4.5 ? float3(1.0, 0.15, 0.1)
                : ci < 5.5 ? float3(0.1, 0.45, 1.0) : float3(1.0, 0.42, 0.0);   // 5, 6: [debug] thrust_debug's own - a counted thrust BLUE, a refused one ORANGE
            alpha = st < 0.5 ? 0.85 : st < 1.5 ? (ci > 4.5 ? 0.55 : 0.35) : 0.6;   // (the thrust's glass a little denser: it reads apart from the swing's)
        }
        c = lerp(c, col, saturate(alpha + 0.6 * rim * rim));
    }
    return c;
}

// vrcam [gameplay] teleport_circle (vr/point_cast.h): the point skill's arc while its button is held - an energy beam from the staff's tip down to the
// circle on the ground - and the circle as a glowing ring. Ray-traced per eye in the capsules' frame (world units relative to where the hands hang, each eye
// from its own camera), no depth (it is a guide: it shows through what stands in front of it). The beam: the pixel ray's nearest approach to its 16
// segments - a white-hot core, a soft glow round it in the colour, a pulse flowing from the staff to the circle and a flicker; vrcam shakes its inner
// points afresh every 45 ms (pointcast::Jitter), so it crackles like lightning. The ring: where the ray meets the circle's ground - a glowing line, a
// slow breath, a wave running out from the middle to it, a faint fill. Added light (screen), never overbright. Cheap: only while PaOn, one loop of 16.
// PaOn = false (the default, and all vrcam sends while nothing is held) leaves the picture exactly as it was.
//   PaPts[i]  xyz the beam's points (world units, relative to where the hands hang), w the way along 0 (the staff) .. 1 (the circle)
//   PaRing    xyz the circle's middle (same frame), w its radius
//   PaLook    rgb the colour, w the strength 0 .. 1 ([gameplay] point_arc_color, point_arc_opacity)
//   PaSize    x the beam's core radius, y the ring's line radius (world units), z seconds (wrapped), w the thinnest a line may get (radians from the eyes)
uniform bool PaOn < hidden = true; > = false;
uniform float4 PaPts[17] < hidden = true; >;
uniform float4 PaRing < hidden = true; >;
uniform float4 PaLook < hidden = true; > = float4(1.0, 0.15, 0.1, 0.6);
uniform float4 PaSize < hidden = true; > = float4(0.04, 0.1, 0.0, 0.0012);

// PARC-BEGIN (cleanroom/tests/point_arc_fx_test.cpp compiles the text between these marks and runs it on WARP)
// The ray o + t d (d unit) and the segment a -> b at their nearest: the distance, with t there (along the ray) and s (along the segment, 0 .. 1).
float RaySegment(float3 o, float3 d, float3 a, float3 b, out float t, out float s)
{
    const float3 ab = b - a, w = o - a;
    const float abab = dot(ab, ab), abd = dot(ab, d), wd = dot(w, d), wab = dot(w, ab);
    const float den = abab - abd * abd;
    s = den > 1e-8 ? saturate((wab - wd * abd) / den) : 0.0;
    t = max(0.0, s * abd - wd);
    s = abab > 1e-8 ? saturate((dot(o + d * t - a, ab)) / abab) : 0.0;   // (the segment's own nearest to that point of the ray)
    return length(o + d * t - (a + ab * s));
}
// The light the beam and the ring give the ray ro + t rd (rd unit), at the strength PaLook.w.
float3 PointArcLight(float3 ro, float3 rd)
{
    const float time = PaSize.z;
    const float3 col = PaLook.rgb;
    const float strength = PaLook.w;
    float3 light = 0.0;
    // the beam
    float best = 1e9, along = 0.0, at = 0.0;
    [loop] for (int i = 0; i < 16; ++i)
    {
        float t, s;
        const float dist = RaySegment(ro, rd, PaPts[i].xyz, PaPts[i + 1].xyz, t, s);
        if (dist < best) { best = dist; along = lerp(PaPts[i].w, PaPts[i + 1].w, s); at = t; }
    }
    const float r = max(PaSize.x, at * PaSize.w);
    const float q = best / r;
    [branch] if (q < 14.0)
    {
        const float core = exp(-q * q * 1.5);
        const float glow = exp(-q * 0.45) * 0.55;
        const float pulse = 0.65 + 0.35 * sin(along * 38.0 - time * 11.0);                    // flowing from the staff to the circle
        const float surge = 0.75 + 0.25 * sin(along * 7.0 - time * 3.1) * sin(time * 2.3);   // a slower swell along it
        const float flicker = 0.85 + 0.15 * sin(time * 61.0 + along * 23.0) * sin(time * 37.0);
        const float3 tint = lerp(col, col.gbr * 0.35 + col * 0.65, 0.5 + 0.5 * sin(along * 6.2832 - time * 1.7));   // the colour shifting along its length
        const float fade = smoothstep(0.0, 0.04, along);   // born at the staff's tip, not cut off there
        light += (tint * glow + lerp(tint, 1.0, 0.75) * core) * pulse * surge * flicker * fade;
    }
    // the ring, where this ray meets its ground
    [branch] if (abs(rd.y) > 1e-4)
    {
        const float t = (PaRing.y - ro.y) / rd.y;
        [branch] if (t > 0.0)
        {
            const float2 h = (ro + rd * t).xz - PaRing.xz;
            const float rr = length(h);
            const float w = max(PaSize.y, t * PaSize.w);
            const float R = PaRing.w;
            const float edge = abs(rr - R) / w;
            const float breath = 0.75 + 0.25 * sin(time * 4.0);
            const float spin = 0.8 + 0.2 * sin((rr > 1e-5 ? atan2(h.y, h.x) : 0.0) * 6.0 + time * 3.0);   // (atan2 of 0, 0 is no number)
            const float wave = frac(time * 0.9);                                                  // a ring running out from the middle
            const float waveEdge = abs(rr - R * wave) / w;
            float ring = exp(-edge * edge * 1.5) * 1.3 + exp(-edge * 0.5) * 0.35;
            ring = ring * breath * spin + exp(-waveEdge * waveEdge * 1.5) * (1.0 - wave) * 0.6;
            const float fill = rr < R ? 0.12 * (0.6 + 0.4 * breath) * smoothstep(R, 0.0, rr) : 0.0;
            light += col * (ring + fill) + ring * ring * 0.15;
        }
    }
    return light * strength;
}
// PARC-END
float3 PointArc(float3 c, float2 p, int eye)
{
    const float3 light = PointArcLight(eye == 0 ? PhantomEye0 : PhantomEye1, PixelRayDir(p, eye));
    return 1.0 - (1.0 - c) * (1.0 - saturate(light));   // screen: adds light, never overbrights
}

// vrcam [hud] loot_beams (vr/loot_beams.h; the idea The Division's, and bearstonem/d2r-pcvr's loot beams): a pillar of light over each item on the
// floor worth one, in the colour the game writes its name in, and a soft glow on the floor round its foot - so loot dropped in a fight is found
// again from inside. Each pixel's ray is tested against each beam's vertical axis (where the ray passes nearest it across the ground); the beam
// counts only where that point lies in front of what the game drew there, so walls, monsters and hills in front hide it and the sky behind does
// not. The core narrows to 30 % at the top and fades out above a quarter of the height; a slow shimmer climbs it. Added light (screen), never
// overbright. BeamOn = false (the default, and all vrcam sends while no beam shows) leaves the picture exactly as it was.
//   BeamPos[i]  xyz the item's spot on the floor (world units, relative to where the hands hang), w its strength 0 .. 1 (fade, brightness)
//   BeamCol[i]  rgb the colour, w a phase for its shimmer
//   BeamShape   x the core's radius at the foot, y the height, z the floor glow's radius (world units), w how many beams
//   BeamMore    x how near the ground must be to the foot's height for the glow (world units), y seconds (wrapped)
// Hard edges (vr/phantom_rect.h draws the pass only in their boxes - lootbeams::Box): nothing past 6 core radii from the axis, below the foot or
// above the top; the floor glow nothing past 2 of its radii or off the foot's height by BeamMore.x.
uniform bool BeamOn < hidden = true; > = false;
uniform float4 BeamPos[16] < hidden = true; >;
uniform float4 BeamCol[16] < hidden = true; >;
uniform float4 BeamShape < hidden = true; > = float4(0.5, 30.0, 2.0, 0.0);
uniform float4 BeamMore < hidden = true; > = float4(0.7, 0.0, 0.0, 0.0);

// BEAMS-BEGIN (cleanroom/tests/loot_beams_fx_test.cpp compiles the text between these marks and runs it on WARP)
// The light the beams give this eye's ray ro + t rd (rd unit); back: the eye's CamBack, sceneZ: the view depth the game drew here (1e9 none).
float3 BeamsLight(float3 ro, float3 rd, float3 back, float sceneZ)
{
    const float rdv = max(dot(rd, -back), 1e-4);
    const float tScene = sceneZ / rdv;                 // along this ray, where the game's picture has its surface
    const bool surf = sceneZ < 1e8;
    const float3 p = ro + rd * tScene;                 // that surface (for the floor glow)
    const float R = max(BeamShape.x, 1e-4), H = max(BeamShape.y, 1e-3), G = max(BeamShape.z, 1e-3);
    const float time = BeamMore.y;
    const float2 dxz = rd.xz;
    const float dd = max(dot(dxz, dxz), 1e-8);
    float3 light = 0.0;
    [loop] for (int i = 0; i < 16; ++i)
    {
        if (i >= (int)BeamShape.w) break;
        const float4 b = BeamPos[i];
        if (b.w <= 0.0) continue;
        const float4 col = BeamCol[i];
        const float t = dot(b.xz - ro.xz, dxz) / dd;   // nearest the axis, across the ground
        [branch] if (t > 0.0)
        {
            const float h = (ro.y + t * rd.y - b.y) / H;   // 0 the floor, 1 the top
            [branch] if (h > 0.0 && h < 1.0)
            {
                const float r = R * lerp(1.0, 0.3, h);
                const float d = length(ro.xz + t * dxz - b.xz) / r;
                [branch] if (d < 6.0)
                {
                    const float front = smoothstep(-R, 0.5 * R, tScene - t);   // in front of what the game drew there
                    const float along = smoothstep(0.0, 0.015, h) * (1.0 - smoothstep(0.25, 1.0, h));
                    const float shimmer = 0.82 + 0.18 * sin(h * 40.0 - time * 2.5 + col.w);
                    const float core = exp(-d * d), halo = exp(-d * d / 9.0) * (1.0 - smoothstep(4.0, 6.0, d));
                    const float a = along * front * shimmer * b.w;
                    light += col.rgb * (0.75 * core + 0.25 * halo) * a + core * core * core * a * 0.1;   // a little white at the very heart
                }
            }
        }
        [branch] if (surf && abs(p.y - b.y) < BeamMore.x)   // the glow on the floor round its foot
        {
            const float g = length(p.xz - b.xz) / G;
            if (g < 2.0) light += col.rgb * exp(-g * g * 2.5) * (0.5 + 0.1 * sin(time * 2.0 + col.w)) * (1.0 - smoothstep(1.6, 2.0, g)) * b.w;
        }
    }
    return light;
}
// BEAMS-END
float3 Beams(float3 c, float3 ro, float3 rd, float3 back, float sceneZ)
{
    return 1.0 - (1.0 - c) * (1.0 - saturate(BeamsLight(ro, rd, back, sceneZ)));   // screen: adds light, never overbrights
}

// vrcam [hud] hand_vitals, style "orbs" (vr/hand_orbs.h, VR first person F4 only): the hero's life (red) and mana (blue) as two glass balls
// with liquid in them, one on the back of each wrist like a medallion. They are real 3D objects, ray-cast per eye in the world's own
// frame (the capsules' and the lines' above: world units, relative to where the hands hang, each eye from its own camera), so they have
// parallax and sit where the wrist is - and the game's depth is read per pixel: a ray stops where the game drew something nearer, so a
// hand, a sleeve or a monster in front hides a ball, and the part of a ball sunk into the arm is cut by the skin. Each ball is dark glass
// with a Fresnel rim and a soft highlight, the liquid filling from the bottom to the life / mana fraction with a slow slosh on its
// surface (horizontal in the world, as a liquid is), mist turning in it, and a halo. The look - the glass, the mist, the halo falling
// off with the radius - follows FlatVR's map orb (its pixel shader PSOrb, which the user allowed taking for the orb alone).
// OrbOn = false (the default, and all vrcam sends while the setting is off) leaves the picture exactly as it was.
//   OrbPos[i]  xyz the ball's middle (world units, relative to where the hands hang), w its radius
//   OrbLook[i] x fill 0 - 1, y opacity 0 - 1 (the user's, faded with the distance from the eyes; 0 = not drawn), z the low-life heartbeat 0 - 1, w 0 life / 1 mana
uniform bool OrbOn < hidden = true; > = false;
uniform float4 OrbPos[2] < hidden = true; >;
uniform float4 OrbLook[2] < hidden = true; >;
// OrbAxis[i].xyz (unit, the world's axes): the way the liquid fills - a fixed direction of the wrist's frame the setting chose (along the arm either way, across the hand either
// way, out of the back of the hand) or the world's up: the level rises along it, the liquid sits on its low side, the surface is the plane across it at the level. Built on the CPU
// from the wrist's frame in the world and nothing the eyes do: each eye only looks at the same wrist.
uniform float4 OrbAxis[2] < hidden = true; >;
// The wrist's frame, unit vectors in the world's axes: OrbBack[i] out of the back of the hand (the medallion's base lies on it, its dome rises along it, the game's globe is a disc
// facing along it), OrbAlong[i] along the hand toward the knuckles (the picture's up). OrbMed: x 1 = the medallion (a glass dome on a metal base), 0 = the full glass ball; y the
// patina 0 - 1; z the metal, 0 gold / 1 bronze / 2 silver; w 1 = the game's globe, as a ball, is a disc fixed on the wrist (0: it turns to the eyes, as the first version did).
uniform float4 OrbBack[2] < hidden = true; >;
uniform float4 OrbAlong[2] < hidden = true; >;
uniform float4 OrbMed < hidden = true; > = float4(0.0, 0.55, 0.0, 0.0);
uniform float OrbTime < hidden = true; > = 0.0;   // seconds, wrapped: the slosh and the mist
// The other look, "the game's own globes": vrcam cuts the game's life and mana globes out of its interface (vr/hud_globes.h) into one texture - the life
// globe's square on its left half, the mana globe's on the right, premultiplied colour and alpha = how much of the world shows through, as the pieces
// above - and OrbPic says so: x 1 = draw that picture on the ball (face-on, upright in the world, the ball's depth and cut as before), y the cut disc's
// radius over half its square. The picture shows the game's real level of liquid, so OrbLook.x (fill) is not used.
uniform float2 OrbPic < hidden = true; > = float2(0.0, 0.94);
texture2D GlobeTex : D2R_GAME_GLOBES;
sampler2D GlobeSmp { Texture = GlobeTex; AddressU = CLAMP; AddressV = CLAMP; };
// [gameplay] melee_skill_armed_icon (vr/armed_icon.h): the ARMED melee skill's icon - the game's own, baked by vrcam into OrbIconTex (premultiplied, already cut to a circle
// with a soft edge, nothing outside it) - lying on the bottom of the MANA medallion's dome, under the liquid and the glass. OrbIcon: x 1 = draw it, y its strength (1: the hero can pay the
// next hit; less: he cannot, the next hit is the plain attack), z the circle's radius over the base's (inside the dome's foot, 0.80), w the soft edge (a fraction of that radius). x 0 (the
// default, and all vrcam sends while it is off or nothing is armed) leaves the medallion exactly as it was. The medallion only (OrbMed.x 1), never the full ball or the game's globes.
uniform float4 OrbIcon < hidden = true; > = float4(0.0, 0.0, 0.70, 0.10);
// [gameplay] melee_skill_armed_icon_depth (vr/armed_icon.h Placement): the icon's height over the floor, over the base's radius - 0 on the bottom (the default, as it first was), up to where its
// circle's rim nearly meets the glass. The effect finds it by the same ray-plane step it finds the floor with, so it lies in the liquid with the medallion's own parallax.
uniform float OrbIconLift < hidden = true; > = 0.0;
uniform float OrbIconLiftM < hidden = true; > = 0.0;   // [gameplay] melee_skill_armed_icon_lift_mm: the icon this many metres over where the depth puts it, off the floor's texture
texture2D OrbIconTex { Width = 128; Height = 128; Format = RGBA8; };
sampler2D OrbIconSmp { Texture = OrbIconTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = LINEAR; MagFilter = LINEAR; };
// The Gestures' Select mode (vr/skill_link_wire.h ArmedSkill): the skill a glyph armed on the LEFT trigger, in the LIFE medallion the same way (the right trigger's in the mana one,
// through OrbIcon above). OrbIconL as OrbIcon; x 0 (the default) leaves the life medallion exactly as it was.
uniform float4 OrbIconL < hidden = true; > = float4(0.0, 0.0, 0.70, 0.10);
texture2D OrbIconLTex { Width = 128; Height = 128; Format = RGBA8; };
sampler2D OrbIconLSmp { Texture = OrbIconLTex; AddressU = CLAMP; AddressV = CLAMP; MinFilter = LINEAR; MagFilter = LINEAR; };
// ORBS-BEGIN (cleanroom/tests/hand_orbs_test.cpp compiles the text between these marks and renders it on a software D3D11 device)
float OrbHash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float OrbNoise(float2 p)
{
    const float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(OrbHash(i), OrbHash(i + float2(1.0, 0.0)), f.x), lerp(OrbHash(i + float2(0.0, 1.0)), OrbHash(i + float2(1.0, 1.0)), f.x), f.y);
}
float OrbFbm(float2 p) { return 0.5 * OrbNoise(p) + 0.3 * OrbNoise(p * 2.07 + 3.1) + 0.2 * OrbNoise(p * 4.3 + 7.7); }
// The liquid's slow slosh: the surface's height above its still level, in radii (about +-1), at a point of it (u: from the middle, in radii).
float OrbWave(float2 u, float t)
{
    return 0.6 * sin(3.1 * u.x + 1.1 * t) + 0.4 * sin(2.6 * u.y - 0.8 * t + 1.7) + 0.15 * sin(5.3 * (u.x + u.y) + 1.9 * t);
}
// The glass of one ball, or of one dome (a half ball whose flat face is the medallion's base), and the liquid in it, along this ray: premultiplied colour and alpha, cover and the opacity
// in. P its middle, R its radius, [ta, tb] the ray's part in the glass (already cut by what is nearer and, for a dome, by its flat face), t0 where the ray enters the whole sphere.
// Fa: the way the liquid fills (the level rises along it, the liquid on the low side - a fixed direction of the wrist's frame, from the CPU: nothing here knows where the eyes are
// but through ro and rd), lo / hi: how far the glass reaches along Fa from its middle (-R .. R for a ball; a dome has less on one side).
float4 OrbGlass(float3 ro, float3 rd, float3 P, float R, float ta, float tb, float t0, float cover, float4 L, float3 Fa, float lo, float hi, float3 tint)
{
    const bool life = L.w < 0.5;
    const float fill = L.x;
    const float amp = 0.035 * R * saturate(min(fill, 1.0 - fill) * 5.0);
    float3 Ub = cross(Fa, float3(0.0, 1.0, 0.0));
    const float ubl = length(Ub);
    Ub = ubl > 1e-3 ? Ub / ubl : float3(1.0, 0.0, 0.0);
    const float3 Vb = cross(Fa, Ub);                       // (Ub, Vb): the surface's own axes, for the slosh
    const float hA = dot(ro - P, Fa), dA = dot(rd, Fa);    // the eye's height over the ball's middle along Fa, and the ray's climb along Fa
    float lev = lo + (hi - lo) * fill;                    // from the ball's middle along Fa
    float tp = 1e9;
    float lq0 = 0.0, lq1 = 0.0, surf = 0.0;
    if (fill >= 0.996)
    {
        lq0 = ta;
        lq1 = tb;
    }
    else if (fill > 0.004)
    {
        const float3 qw = ro + rd * (0.5 * (ta + tb)) - P;
        lev += amp * OrbWave(float2(dot(qw, Ub), dot(qw, Vb)) / R, OrbTime);
        if (abs(dA) > 1e-5) tp = (lev - hA) / dA;
        const bool belowA = hA + dA * ta < lev, belowB = hA + dA * tb < lev;
        if (belowA && belowB) { lq0 = ta; lq1 = tb; }
        else if (belowA) { lq0 = ta; lq1 = clamp(tp, ta, tb); }
        else if (belowB) { lq0 = clamp(tp, ta, tb); lq1 = tb; surf = 1.0; }
    }
    const float thick = max(lq1 - lq0, 0.0) / R;          // the liquid along this ray, in radii
    float la = 1.0 - exp(-thick * 3.5);
    const float3 deepC = life ? float3(0.34, 0.012, 0.025) : float3(0.03, 0.09, 0.42);
    const float3 brightC = life ? float3(0.98, 0.12, 0.10) : float3(0.30, 0.62, 1.0);
    const float3 Ld = normalize(float3(-0.35, 0.78, 0.52));   // the light: fixed in the world, whatever the head or the hand does
    float3 lcol = float3(0.0, 0.0, 0.0);
    if (la > 0.0 || surf > 0.5)
    {
        const float3 qm = ro + rd * (0.5 * (lq0 + lq1));
        const float hf = saturate((dot(qm - P, Fa) - lo) / max((hi - lo) * fill, 1e-4));   // 1 at the surface, 0 at the far end from it
        lcol = lerp(deepC, brightC, 0.30 + 0.70 * hf) * lerp(1.0, 0.62, saturate(thick * 0.9));
        const float mist = OrbNoise((qm.xz - P.xz) / R * 3.0 + float2(OrbTime * 0.11, -OrbTime * 0.07)) * OrbNoise((qm.xy - P.xy) / R * 4.0 - float2(OrbTime * 0.09, OrbTime * 0.05));
        lcol *= (0.80 + 0.5 * mist) * (1.0 + 0.55 * L.z);
        if (surf > 0.5)   // the liquid's top, seen from above: bright, lit, with a lighter ring where it climbs the glass
        {
            const float3 qs = ro + rd * lq0;
            const float2 us = float2(dot(qs - P, Ub), dot(qs - P, Vb)) / R;
            const float e = 0.05, k = amp / R / (2.0 * e);
            const float sx = (OrbWave(us + float2(e, 0.0), OrbTime) - OrbWave(us - float2(e, 0.0), OrbTime)) * k;
            const float sz = (OrbWave(us + float2(0.0, e), OrbTime) - OrbWave(us - float2(0.0, e), OrbTime)) * k;
            const float3 ns = normalize(Fa - sx * Ub - sz * Vb);
            float3 top = brightC * (0.62 + 0.32 * saturate(dot(ns, Ld))) * (1.0 + 0.45 * L.z);
            top += float3(1.0, 0.95, 0.9) * (pow(saturate(dot(reflect(rd, ns), Ld)), 40.0) * 0.35);
            top += tint * (0.45 * smoothstep(0.78, 1.0, length(qs - P) / R));
            lcol = lerp(lcol, top, 0.85);
            la = max(la, 0.92);
        }
    }

    // the glass in front: nearly clear, a milky Fresnel rim, a sharp highlight on the upper left and a broad faint one
    const float3 q0 = ro + rd * max(t0, 0.0);
    const float3 n0 = normalize(q0 - P);
    const float ndv = saturate(dot(n0, -rd));
    const float fres = pow(1.0 - ndv, 3.0);
    const float sa = saturate(0.05 + 0.50 * fres);
    const float ndh = saturate(dot(n0, normalize(Ld - rd)));
    const float spec = pow(ndh, 160.0) * 0.85 + pow(ndh, 18.0) * 0.08;
    const float3 shell = lerp(float3(0.78, 0.84, 0.92), tint, 0.45) * (0.55 + 0.90 * fres);
    const float3 C = lcol * (la * (1.0 - sa)) + shell * sa + float3(1.0, 0.97, 0.92) * spec;
    const float A = saturate(la * (1.0 - sa) + sa + 0.7 * spec);
    return float4(C * (cover * L.y), A * cover * L.y);
}
// One full glass ball seen from this eye (ro) along this ray (rd): premultiplied colour and alpha to lay over the picture (the halo's light is added to the colour only).
// back: this eye's back axis; sceneZ: the view depth of what the game drew at this pixel (1e9 where nothing was); Bk, Al: the wrist's frame (out of the back of the hand, along it).
float4 OneOrb(float3 ro, float3 rd, float3 back, float sceneZ, float4 P, float4 L, float4 Ax, float3 Bk, float3 Al)
{
    const float R = P.w;
    const float3 oc = ro - P.xyz;
    const float b = dot(oc, rd);
    const float h = b * b - (dot(oc, oc) - R * R);
    const float fw = max(fwidth(h), 1e-9);                // (taken before any early return: derivatives need every pixel)
    float4 res = float4(0.0, 0.0, 0.0, 0.0);
    if (L.y <= 0.001 || R <= 0.0) return res;
    const float rdv = max(dot(rd, -back), 1e-4);          // view depth gained per unit along the ray
    const bool life = L.w < 0.5;
    const float3 tint = life ? float3(1.0, 0.18, 0.12) : float3(0.25, 0.55, 1.0);

    // the halo: strongest at the rim, gone by two radii, not drawn through what is nearer
    const float dmin = b < 0.0 ? sqrt(max(dot(oc, oc) - b * b, 0.0)) : length(oc);
    if (dmin > R)
    {
        const float d = (dmin - R) / R;
        const float vis = saturate((sceneZ - max(-b, 0.0) * rdv) / (0.6 * R));
        const float g = exp(-d * 3.4) * (0.14 + 0.38 * L.z) * vis * (1.0 - smoothstep(1.5, 2.6, d));
        res.rgb = tint * (g * L.y);
    }
    if (h <= 0.0) return res;
    const float sq = sqrt(h);
    const float t0 = -b - sq, t1 = -b + sq;
    if (t1 <= 0.0) return res;
    const float tScene = sceneZ / rdv;                    // along this ray, where the game's picture has its surface
    const float ta = max(t0, 0.0);
    if (ta >= tScene) return res;                         // something nearer hides the whole ball here
    const float tb = min(t1, tScene + 0.02 * R);          // ... and what is sunk into it is cut by that surface
    const float cover = saturate(h / fw);                 // a pixel-wide soft edge

    if (OrbPic.x > 0.5)   // the game's own globe: its picture laid on a disc of the ball's radius through its middle
    {
        float3 rgt, upv = float3(0.0, 1.0, 0.0);
        float2 pq;
        if (OrbMed.w > 0.5)   // fixed on the wrist: the disc lies on the back of the hand (its normal out of it), the picture's up along the hand - it turns with the wrist, not with the eyes
        {
            const float dn = dot(rd, Bk);
            if (abs(dn) < 1e-4) return res;
            const float tp = dot(P.xyz - ro, Bk) / dn;
            if (tp <= 0.0 || tp >= tScene) return res;
            const float3 q = ro + rd * tp - P.xyz;
            rgt = cross(Al, Bk);
            pq = float2(dn < 0.0 ? dot(q, rgt) : -dot(q, rgt), dot(q, Al)) / R;   // (seen from under it the picture is mirrored, as a sticker is)
        }
        else                  // facing the eyes, upright in the world (the first version)
        {
            const float3 vd = normalize(P.xyz - ro);
            rgt = cross(vd, float3(0.0, 1.0, 0.0));
            const float rl = length(rgt);
            rgt = rl > 1e-4 ? rgt / rl : float3(1.0, 0.0, 0.0);
            upv = cross(rgt, vd);
            const float3 o = (ro + rd * max(t0, 0.0) - P.xyz) / R;
            pq = float2(dot(o, rgt), dot(o, upv));
        }
        float2 tuv = float2(0.5 + 0.5 * OrbPic.y * pq.x, 0.5 - 0.5 * OrbPic.y * pq.y);
        tuv.x = 0.5 * ((life ? 0.0 : 1.0) + tuv.x);
        const float4 pic = tex2Dlod(GlobeSmp, float4(tuv, 0.0, 0.0));
        const float k = (1.0 - smoothstep(0.90, 1.0, length(pq))) * (OrbMed.w > 0.5 ? 1.0 : cover) * L.y;
        res.rgb += min(pic.rgb, float3(8.0, 8.0, 8.0)) * (k * (1.0 + 0.35 * L.z));
        res.a = saturate(1.0 - pic.a) * k;
        return res;
    }

    const float4 g = OrbGlass(ro, rd, P.xyz, R, ta, tb, t0, cover, L, normalize(Ax.xyz), -R, R, tint);
    res.rgb += g.rgb;
    res.a = g.a;
    return res;
}

// ---- the medallion: a glass dome on a metal base ---------------------------------------------------------------------------------------------------------------------------
// In the wrist's frame (S across, Al along the hand, Bk out of the back of the hand), the middle P on the base's top plane, units of the base's radius Rb = P.w (vr/hand_orbs.h kDomeR ...):
// the plate (radius 1, 0.20 thick under the plane, a beaded lip with a groove), a raised bezel ring round the dome's foot (to 0.91, 0.09 high) and the dome (a half ball of radius
// 0.80, its flat face on the plane) with the liquid in it. The metal is gold / bronze / silver, aged by OrbMed.y (the patina: dark verdigris in the crevices and low parts, bright worn
// metal on the raised edges, a little noise) - all of it worked out from the position in the medallion's OWN frame, so it does not swim as the hand moves.
float3 OrbMetalBase(float m) { return m < 0.5 ? float3(0.56, 0.37, 0.11) : m < 1.5 ? float3(0.46, 0.24, 0.12) : float3(0.40, 0.42, 0.46); }
float3 OrbMetalWorn(float m) { return m < 0.5 ? float3(0.98, 0.78, 0.36) : m < 1.5 ? float3(0.92, 0.58, 0.32) : float3(0.76, 0.78, 0.82); }
float3 OrbMetalDark(float m) { return m < 0.5 ? float3(0.07, 0.05, 0.02) : m < 1.5 ? float3(0.06, 0.04, 0.03) : float3(0.05, 0.05, 0.06); }
float3 OrbMetalAge(float m) { return m < 0.5 ? float3(0.10, 0.20, 0.13) : m < 1.5 ? float3(0.12, 0.27, 0.20) : float3(0.09, 0.10, 0.13); }       // the dark patina
float3 OrbMetalAgeLight(float m) { return m < 0.5 ? float3(0.24, 0.43, 0.33) : m < 1.5 ? float3(0.30, 0.55, 0.45) : float3(0.18, 0.20, 0.24); }   // its pale bloom
// The metal at a point of the medallion. kind: 0 the plate's lip, 1 the bezel's top, 2 the bezel's outer wall, 3 the plate's side, 4 its underside, 5 the floor inside the dome.
// ql: the point in the medallion's frame over Rb; nW: the surface's normal in the world; Ld: the light.
float3 OrbMetalColor(float kind, float3 ql, float3 nW, float3 rd)
{
    const float m = OrbMed.z, pat = OrbMed.y;
    const float r = length(ql.xy), ang = atan2(ql.y, ql.x);
    float crev = 0.0, edge = 0.0, beads = 0.0, groove = 0.0;
    if (kind < 0.5)                  // the lip: the foot of the bezel is a crevice, a groove, a ring of beads at the rim
    {
        crev = 1.0 - smoothstep(0.915, 0.945, r);
        groove = 1.0 - smoothstep(0.0, 0.010, abs(r - 0.945));
        beads = smoothstep(0.953, 0.965, r) * (0.5 + 0.5 * cos(ang * 32.0));
        edge = beads * 0.9 + smoothstep(0.985, 1.0, r) * 0.5;
    }
    else if (kind < 1.5)             // the bezel's top: worn bright at its outer edge, a crevice where it meets the glass
    {
        crev = 1.0 - smoothstep(0.795, 0.86, r);
        edge = smoothstep(0.83, 0.905, r);
    }
    else if (kind < 2.5) { crev = 1.0 - smoothstep(0.0, 0.07, ql.z); edge = smoothstep(0.05, 0.09, ql.z); }          // the bezel's wall: dark at its foot, bright at its top edge
    else if (kind < 3.5) { crev = 0.22 + 0.5 * (1.0 - smoothstep(-0.20, -0.02, ql.z)); edge = smoothstep(-0.06, 0.0, ql.z); }   // the plate's side
    else if (kind < 4.5) { crev = 1.0; }
    else { crev = 0.65; }            // the floor under the glass
    const float n = OrbFbm(ql.xy * 9.0 + ql.z * 6.0 + kind * 3.7);
    const float n2 = OrbFbm(ql.xy * 31.0 + kind * 1.3);
    // the patina: where it is low, where the noise says, never on a worn edge
    const float age = saturate(((0.25 + 0.85 * crev + 1.2 * (n - 0.45)) * pat * 1.7 - 0.55 * edge) * 1.25);
    float3 albedo = lerp(OrbMetalBase(m), OrbMetalWorn(m), saturate(edge * (0.55 + 0.45 * (1.0 - pat))) * 0.9);
    albedo *= 0.88 + 0.24 * n2;
    albedo = lerp(albedo, OrbMetalDark(m), saturate(groove * 0.8 + crev * 0.35 * (0.3 + pat)));
    albedo *= 1.0 - 0.42 * pat * saturate(n * 1.6 - 0.35) * (1.0 - edge);                  // tarnish: darker in patches
    albedo = lerp(albedo, lerp(OrbMetalAge(m), OrbMetalAgeLight(m), saturate((n2 - 0.35) * 2.0) * saturate(pat * 1.2)), age * 0.92);
    albedo *= 1.0 - 0.28 * beads * (1.0 - edge);
    // light: a sun fixed in the world, a sky above and the dark below, a metal's sheen (less where it is aged)
    const float3 Ld = normalize(float3(-0.35, 0.78, 0.52));
    const float3 refl = reflect(rd, nW);
    const float sky = saturate(0.5 + 0.5 * refl.y);
    const float sheen = (0.35 + 0.65 * (1.0 - age)) * (0.15 + 0.85 * smoothstep(0.1, 0.9, n));
    const float diff = 0.20 + 0.52 * saturate(dot(nW, Ld)) + 0.22 * saturate(0.5 + 0.5 * nW.y);
    float3 col = albedo * diff + albedo * sheen * (0.10 + 0.50 * sky * sky) + float3(1.0, 0.93, 0.80) * (pow(saturate(dot(refl, Ld)), 24.0) * 0.30 * sheen);
    return col;
}
// The medallion seen from this eye along this ray: premultiplied colour and alpha, as OneOrb. back / sceneZ as there; Bk, Al the wrist's frame.
float4 OneMedalCore(float3 ro, float3 rd, float3 back, float sceneZ, float4 P, float4 L, float4 Ax, float3 Bk, float3 Al, float fw)
{
    const float Rb = P.w;
    const float3 oc = ro - P.xyz;
    const float b = dot(oc, rd);
    const float Rd0 = 0.80 * Rb;
    const float h3 = b * b - (dot(oc, oc) - Rd0 * Rd0);
    float4 res = float4(0.0, 0.0, 0.0, 0.0);
    const float rdv = max(dot(rd, -back), 1e-4);
    const bool life = L.w < 0.5;
    const float3 tint = life ? float3(1.0, 0.18, 0.12) : float3(0.25, 0.55, 1.0);
    const float tScene = sceneZ / rdv;

    // the wrist's frame, square (the CPU's is; this is for an old or odd one) and the ray in it, in real units (d is a unit vector too)
    const float3 Bn = normalize(Bk);
    float3 Aq = Al - Bn * dot(Al, Bn);
    const float aql = length(Aq);
    Aq = aql > 1e-4 ? Aq / aql : cross(Bn, float3(1.0, 0.0, 0.0));
    const float3 Sx = cross(Aq, Bn);
    const float3 o = float3(dot(oc, Sx), dot(oc, Aq), dot(oc, Bn)), d = float3(dot(rd, Sx), dot(rd, Aq), dot(rd, Bn));
    const float Rd = Rd0, T = 0.20 * Rb, Hb = 0.09 * Rb, Rz = 0.91 * Rb, Rin = sqrt(Rd * Rd - Hb * Hb);

    // the metal: the nearest of the plate's top (and the floor inside the dome), the bezel's top, its outer wall, the plate's side and its underside
    float tm = 1e9, kind = -1.0;
    float3 nl = float3(0.0, 0.0, 1.0);
    if (abs(d.z) > 1e-6)
    {
        float t = -o.z / d.z;                                   // the plane z = 0
        if (t > 0.0)
        {
            const float3 q = o + d * t;
            const float r = length(q.xy);
            if (r <= Rb) { tm = t; kind = r >= Rz ? 0.0 : 5.0; nl = float3(0.0, 0.0, d.z < 0.0 ? 1.0 : -1.0); }
        }
        t = (Hb - o.z) / d.z;                                   // the bezel ring's top
        if (t > 0.0 && t < tm)
        {
            const float r = length((o + d * t).xy);
            if (r >= Rin && r <= Rz) { tm = t; kind = 1.0; nl = float3(0.0, 0.0, d.z < 0.0 ? 1.0 : -1.0); }
        }
        t = (-T - o.z) / d.z;                                   // the underside
        if (t > 0.0 && t < tm && d.z > 0.0)
        {
            const float r = length((o + d * t).xy);
            if (r <= Rb) { tm = t; kind = 4.0; nl = float3(0.0, 0.0, -1.0); }
        }
    }
    const float a2 = dot(d.xy, d.xy);
    if (a2 > 1e-8)
    {
        const float b2 = dot(o.xy, d.xy), c0 = dot(o.xy, o.xy);
        float dc = b2 * b2 - a2 * (c0 - Rz * Rz);               // the bezel's outer wall, z in [0, Hb]
        if (dc > 0.0)
        {
            const float t = (-b2 - sqrt(dc)) / a2;
            const float z = o.z + d.z * t;
            if (t > 0.0 && t < tm && z >= 0.0 && z <= Hb) { tm = t; kind = 2.0; const float3 q = o + d * t; nl = float3(q.xy / Rz, 0.0); }
        }
        dc = b2 * b2 - a2 * (c0 - Rb * Rb);                     // the plate's side, z in [-T, 0]
        if (dc > 0.0)
        {
            const float t = (-b2 - sqrt(dc)) / a2;
            const float z = o.z + d.z * t;
            if (t > 0.0 && t < tm && z >= -T && z <= 0.0) { tm = t; kind = 3.0; const float3 q = o + d * t; nl = float3(q.xy / Rb, 0.0); }
        }
    }
    float3 metal = float3(0.0, 0.0, 0.0);
    bool metalOn = kind > -0.5 && tm < tScene;
    float ma = 1.0;   // the alpha of what lies behind the glass here (the metal: 1; the icon alone, over nothing of the medallion: its own)
    if (metalOn)
    {
        const float3 ql = (o + d * tm) / Rb;
        const float3 nW = normalize(Sx * nl.x + Aq * nl.y + Bn * nl.z);
        metal = OrbMetalColor(kind, ql, nW, rd);
    }
    float ia = 0.0, ti = -1.0;   // the armed skill's icon here: its strength in, and where along the ray (-1 none)
    const float4 iconP = life ? OrbIconL : OrbIcon;   // the life medallion's icon (a skill a glyph armed on the left trigger), else the mana one's
    [branch] if (iconP.x > 0.5 && OrbPic.x < 0.5)   // a medallion with an icon: it lies flat in the dome, on its floor or lifted OrbIconLift over it, its up along the hand
    {
        const float zi = max(OrbIconLift, 0.0) * Rb + max(OrbIconLiftM, 0.0);
        if (zi <= 1e-4 * Rb) { if (metalOn && kind > 4.5) ti = tm; }                           // on the bottom: the floor's own hit, as it first was
        else if (d.z < -1e-6) { const float t = (zi - o.z) / d.z; if (t > 0.0 && t < tm && t < tScene) ti = t; }   // lifted: the plane z = zi, seen from above, before the floor
        if (ti > 0.0)
        {
            const float2 pq = (o.xy + d.xy * ti) / (Rb * max(iconP.z, 1e-3));
            const float r = length(pq);
            if (r < 1.0)
            {
                const float4 uvi = float4(0.5 + 0.5 * pq.x, 0.5 - 0.5 * pq.y, 0.0, 0.0);
                const float4 ic = life ? tex2Dlod(OrbIconLSmp, uvi) : tex2Dlod(OrbIconSmp, uvi);   // (premultiplied)
                const float k = (1.0 - smoothstep(1.0 - iconP.w, 1.0, r)) * saturate(iconP.y);     // the circle's soft edge again (vr/armed_icon.h CircleCover), the strength
                const float shade = 0.80 + 0.20 * saturate(dot(Bn, normalize(float3(-0.35, 0.78, 0.52))));     // the medallion's own light, a little (the floor's normal: the plane's)
                ia = saturate(ic.a * k);
                if (metalOn) metal = metal * (1.0 - ia) + ic.rgb * (k * shade);
                else { metal = ic.rgb * (k * shade); ma = ia; metalOn = ia > 0.0; }
            }
        }
    }

    if (OrbPic.x > 0.5)   // the game's own globe on this base: its picture as a disc on the plane, under the bezel ring, its up along the hand
    {
        float4 disc = float4(0.0, 0.0, 0.0, 0.0);
        if (abs(d.z) > 1e-6)
        {
            const float zp = 0.025 * Rb;
            const float t = (zp - o.z) / d.z;
            if (t > 0.0 && t < tm && t < tScene)
            {
                const float3 q = o + d * t;
                const float2 pq = float2(d.z < 0.0 ? q.x : -q.x, q.y) / Rd;
                float2 tuv = float2(0.5 + 0.5 * OrbPic.y * pq.x, 0.5 - 0.5 * OrbPic.y * pq.y);
                tuv.x = 0.5 * ((life ? 0.0 : 1.0) + tuv.x);
                const float4 pic = tex2Dlod(GlobeSmp, float4(tuv, 0.0, 0.0));
                const float k = (1.0 - smoothstep(0.90, 1.0, length(pq))) * L.y;
                disc = float4(min(pic.rgb, float3(8.0, 8.0, 8.0)) * (k * (1.0 + 0.35 * L.z)), saturate(1.0 - pic.a) * k);
            }
        }
        res.rgb += disc.rgb + metal * (metalOn ? (1.0 - disc.a) * L.y : 0.0);
        res.a = saturate(disc.a + (metalOn ? (1.0 - disc.a) * L.y : 0.0));
        return res;
    }

    // the glass dome: the sphere's part over the plane, in front of the metal and the scene
    if (h3 > 0.0)
    {
        const float sq = sqrt(h3);
        const float t0 = -b - sq, t1 = -b + sq;
        float ta = t0, tb = t1;
        const float tz = abs(d.z) > 1e-6 ? -o.z / d.z : (o.z >= 0.0 ? -1e9 : 1e9);   // where the ray crosses the plane
        if (d.z > 0.0) ta = max(ta, tz);
        else if (d.z < 0.0) tb = min(tb, tz);
        else if (o.z < 0.0) tb = -1.0;
        ta = max(ta, 0.0);
        if (tb > ta && ta < tScene && ta < tm)
        {
            float tbe = min(tb, min(tm, tScene + 0.02 * Rb));
            if (ia > 0.0) tbe = lerp(tbe, min(tbe, ti), ia);   // a lifted icon hides the liquid under it (on the bottom ti is tm: no change)
            const float cover = saturate(h3 / fw);
            const float3 Fa = normalize(Ax.xyz);
            const float cb = dot(Fa, Bn), sb = sqrt(saturate(1.0 - cb * cb));
            const float lo = cb >= 0.0 ? -Rd * sb : -Rd, hi = cb >= 0.0 ? Rd : Rd * sb;   // the half ball's reach along the fill axis: the level runs over exactly that
            float4 g = OrbGlass(ro, rd, P.xyz, Rd, ta, tbe, t0, cover, L, Fa, lo, hi, tint);
            g *= 1.0 - 0.6 * ia;   // the icon shows through the liquid over it (the liquid's own colour still on it): seen, not drowned at full mana
            const float3 behind = metalOn ? metal * (L.y * (1.0 - g.a)) : float3(0.0, 0.0, 0.0);
            res.rgb += g.rgb + behind;
            res.a = saturate(g.a + (metalOn ? (1.0 - g.a) * L.y * ma : 0.0));
            return res;
        }
    }
    if (metalOn)
    {
        res.rgb += metal * L.y;
        res.a = L.y * ma;
    }
    return res;
}
float4 OneMedal(float3 ro, float3 rd, float3 back, float sceneZ, float4 P, float4 L, float4 Ax, float3 Bk, float3 Al)
{
    const float Rb = P.w;
    const float3 oc = ro - P.xyz;
    const float b = dot(oc, rd);
    const float Rbound = Rb * 1.03;                       // a sphere round all of it
    const float h = b * b - (dot(oc, oc) - Rbound * Rbound);
    const float Rd0 = 0.80 * Rb;
    const float h3 = b * b - (dot(oc, oc) - Rd0 * Rd0);   // the dome's sphere (the same middle)
    const float fw = max(fwidth(h3), 1e-9);               // (taken before any early return: derivatives need every pixel)
    float4 res = float4(0.0, 0.0, 0.0, 0.0);
    if (L.y <= 0.001 || Rb <= 0.0) return res;
    const float rdv = max(dot(rd, -back), 1e-4);
    const float3 tint = L.w < 0.5 ? float3(1.0, 0.18, 0.12) : float3(0.25, 0.55, 1.0);
    // the halo: round the medallion's own size (a little under the base's radius, so no dark gap shows round a medallion seen from the side), not drawn through what is nearer
    const float Rh = 0.92 * Rb;
    const float dmin = b < 0.0 ? sqrt(max(dot(oc, oc) - b * b, 0.0)) : length(oc);
    const float dh = max(dmin - Rh, 0.0) / Rh;             // (full strength inside that radius too, under the medallion: no dark disc behind one seen from the side)
    const float vis = saturate((sceneZ - max(-b, 0.0) * rdv) / (0.6 * Rb));
    const float3 hal = tint * (exp(-dh * 3.4) * (0.14 + 0.38 * L.z) * vis * (1.0 - smoothstep(1.5, 2.6, dh)) * L.y * 0.85);
    if (h <= 0.0) { res.rgb = hal; return res; }
    res = OneMedalCore(ro, rd, back, sceneZ, P, L, Ax, Bk, Al, fw);
    res.rgb += hal * (1.0 - res.a);
    return res;
}
// Both balls, or both medallions, over the colour `c` of this pixel: the farther one first.
float3 Orbs(float3 c, float3 ro, float3 rd, float3 back, float sceneZ)
{
    const int first = length(OrbPos[0].xyz - ro) > length(OrbPos[1].xyz - ro) ? 0 : 1;
    float4 o;
    [branch] if (OrbMed.x > 0.5) o = OneMedal(ro, rd, back, sceneZ, OrbPos[first], OrbLook[first], OrbAxis[first], OrbBack[first].xyz, OrbAlong[first].xyz);
    else o = OneOrb(ro, rd, back, sceneZ, OrbPos[first], OrbLook[first], OrbAxis[first], OrbBack[first].xyz, OrbAlong[first].xyz);
    c = c * (1.0 - o.a) + o.rgb;
    [branch] if (OrbMed.x > 0.5) o = OneMedal(ro, rd, back, sceneZ, OrbPos[1 - first], OrbLook[1 - first], OrbAxis[1 - first], OrbBack[1 - first].xyz, OrbAlong[1 - first].xyz);
    else o = OneOrb(ro, rd, back, sceneZ, OrbPos[1 - first], OrbLook[1 - first], OrbAxis[1 - first], OrbBack[1 - first].xyz, OrbAlong[1 - first].xyz);
    return c * (1.0 - o.a) + o.rgb;
}
// ORBS-END

// vrcam [hud] merc_tint (vr/merc_tint.h, VR first person F4 only): the hero's mercenary tinted red while it is below the threshold of
// its life. What the game drew inside the merc's body capsule - the one hit by touch sweeps: MonStats' footprint and height of its class
// at its place - takes the red, found by putting this pixel's drawn point back in the world by the game's depth; the ground under it (the
// capsule ends a radius above the floor) and what stands in front of it stay as they are. A colour over the finished picture and nothing
// else; MercOn = false (the default, and all vrcam sends while the setting is off or the merc is well) is the picture bit for bit.
//   MercA  xyz the capsule's bottom (world units, relative to where the hands hang, like the capsules above), w its radius
//   MercB  xyz its top, w the strength 0 - 1
uniform bool MercOn < hidden = true; > = false;
uniform float4 MercA < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float4 MercB < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
// MERC-BEGIN (cleanroom/tests/merc_tint_test.cpp compiles the text between these marks and runs it on WARP against vr/merc_tint.h)
// How much of the tint the drawn point q gets: 1 well inside the capsule, 0 outside, a soft edge over the outer fifth of the radius.
float MercInside(float3 q)
{
    const float3 a = MercA.xyz, ab = MercB.xyz - MercA.xyz;
    const float k = saturate(dot(q - a, ab) / max(dot(ab, ab), 1e-8));
    const float r = MercA.w;
    return r > 0.0 ? smoothstep(r, 0.8 * r, length(q - (a + ab * k))) : 0.0;
}
// Toward the red by amount: the brightness kept in the red, green and blue let down.
float3 MercTinted(float3 c, float amount)
{
    const float luma = dot(c, float3(0.2126, 0.7152, 0.0722));
    return lerp(c, float3(max(c.r, luma * 1.25), c.g * 0.3, c.b * 0.3), saturate(amount));
}
// MERC-END
// along: the drawn point's distance along the view's axis (the game's depth); from far (nothing drawn) nothing.
float3 MercTint(float3 c, float3 ro, float3 rd, float3 back, float along)
{
    const float cosA = dot(rd, -back);
    if (along >= 1e8 || cosA < 1e-4) return c;
    return MercTinted(c, MercB.w * MercInside(ro + rd * (along / cosA)));
}
// vrcam [bow] quiver_orbs (vr/bow_orbs.h, VR first person F4 only, a bow in hand): a row of energy orbs along the bow's stave, one for every bow skill the hero has and one for the
// plain shot. Real 3D points, ray-cast per eye in the world's own frame (the hand orbs' above: world units, relative to where the hands hang, each eye from its own camera), so they
// have parallax and follow the bow - and the game's depth is read per pixel the way the wrist medallions read it, so a hand, a sleeve, the bow or a monster in front of an orb hides it.
// Each is a soft glowing ball in its skill's colour with a white-hot heart and a halo, drawn as light over the picture (a screen blend: it adds and never overbrights). The skill the slot
// holds now is bigger and brighter and beats slowly. The orb the free hand is at (hover 1) grows to 1.6 times and goes white-hot and bright; the orbs the hand is nearing show a part of
// that, so the player sees the one ahead of the grab. QvN = 0 (the default, and all vrcam sends while the setting is off, the bow is drawn or not in hand) leaves the
// picture exactly as it was.
//   QvPos[i]  xyz the orb's middle (world units, relative to where the hands hang), w its radius
//   QvCol[i]  rgb its colour, w = 2 * current + hover: current 1 = the skill the slot holds now; hover 0 - 1 = how near the free hand is (1: it is at the orb)
uniform float QvN < hidden = true; > = 0.0;
uniform float4 QvPos[12] < hidden = true; >;
uniform float4 QvCol[12] < hidden = true; >;
uniform float QvTime < hidden = true; > = 0.0;   // seconds, wrapped: the slow beat of the current orb
// QUIVER-ORBS-BEGIN (cleanroom/tests/bow_orbs_fx_test.cpp compiles the text between these marks and runs it on a software D3D11 device)
float3 QuiverOrbs(float3 c, float3 ro, float3 rd, float3 back, float sceneZ)
{
    const float rdv = max(dot(rd, -back), 1e-4);                       // view depth gained per unit along the ray
    [loop] for (int i = 0; i < 12; ++i)
    {
        if (i >= (int)QvN) break;
        const float3 oc = ro - QvPos[i].xyz;
        const float b = dot(oc, rd);
        if (b >= 0.0) continue;                                         // the orb is behind this eye
        const float s = QvCol[i].w;
        const float cur = s > 1.5 ? 1.0 : 0.0;
        const float hov = saturate(s - 2.0 * cur);
        const float R = QvPos[i].w * (1.0 + 0.25 * cur + 0.60 * hov);
        if (R <= 0.0) continue;
        const float x = sqrt(max(dot(oc, oc) - b * b, 0.0)) / R;        // the ray's distance from the middle, in radii
        if (x > 3.2) continue;
        // What is nearer hides it, as the wrist medallions do (OneOrb): through the ball, the ray's own way into it against where the game's picture has its surface (tScene) -
        // nothing of the ball where the scene is nearer than its front, and what is sunk into it hides the part behind (the share of the chord in front of that surface); the
        // halo beside it by the ball's middle, with the medallions' soft edge. No exception for the orb the hand is at: fingers in front of it hide it, the ball round them shows.
        float vis;
        if (x < 1.0)
        {
            const float tScene = sceneZ / rdv;                          // along this ray, where the game's picture has its surface
            const float hc = R * sqrt(1.0 - x * x);
            const float ta = max(-b - hc, 0.0), tb = -b + hc;           // the ray's part in the ball
            if (ta >= tScene) continue;                                 // something nearer hides the ball here
            vis = saturate((min(tb, tScene) - ta) / max(tb - ta, 1e-6 * R));
        }
        else vis = saturate((sceneZ - (-b) * rdv) / (0.6 * R));
        if (vis <= 0.0) continue;
        const float pulse = 1.0 + cur * 0.12 * sin(QvTime * 5.0 + (float)i);
        const float core = 1.0 - smoothstep(0.35, 1.0, x);              // the body of the ball
        const float hot = pow(saturate(1.0 - x), 2.5);                  // the white-hot heart
        const float rim = smoothstep(0.55, 0.9, x) * (1.0 - smoothstep(0.9, 1.05, x));   // a brighter edge
        const float halo = x > 1.0 ? exp(-(x - 1.0) * 2.4) * (1.0 - smoothstep(1.8, 3.2, x)) : 0.0;
        const float bright = (0.65 + 0.45 * cur + 1.10 * hov) * pulse;
        const float3 col = lerp(QvCol[i].rgb, float3(1.0, 1.0, 1.0), 0.35 * hov);   // the orb the hand is at goes toward white
        const float3 light = col * (core * 0.8 + rim * (0.5 + 0.8 * hov) + halo * 0.55) + float3(1.0, 1.0, 1.0) * (hot * (0.5 + 0.3 * hov));
        c = 1.0 - (1.0 - c) * (1.0 - saturate(light * (bright * vis)));  // screen: adds light, never overbrights
    }
    return c;
}
// QUIVER-ORBS-END
// vrcam [bow] arrow_fx (vr/bow_quiver.h Element, VR first person F4 only, a bow in hand, the string drawn): the nocked arrow burns, freezes or crackles by the skill that is loaded -
// Fire / Exploding / Immolation Arrow flames and embers, Cold / Ice / Freezing Arrow frost, crystals and a falling mist, Magic Arrow an arcane glow with sparks circling the shaft. Our own
// procedural light (no textures, no particles of the game's): each pixel's ray is ray-cast per eye in the world's own frame, like the quiver orbs above (world units, relative to where the
// hands hang, each eye from its own camera), so it has parallax; the game's depth is read per pixel, so a hand, a sleeve or a monster in front of the arrow hides it. The body of the effect
// is a short march through a noisy density round the arrow's head; sparks, glints and crystals are exact (a ray to a point or a short segment), so they never grain. A pixel whose ray
// passes nowhere near the head or the shaft costs a handful of instructions and stops. The result is added as light (a screen blend: it adds and never overbrights). AfOn = 0 (the default,
// and all vrcam sends while the setting is off, the string is not drawn or the skill has no element) leaves the picture exactly as it was.
//   AfOn      0 off, 1 fire, 2 frost, 3 arcane
//   AfA       xyz the arrow's nock end (the string hand), w the effect's size: the radius of the flame round the head (world units)
//   AfB       xyz the arrow's head, w the strength (1 = the base brightness; a heavier skill, and the swell when a skill is loaded, are more)
//   AfTime    seconds, wrapped: the flames rise, the mist falls and the sparks fly with it
uniform float AfOn < hidden = true; > = 0.0;
uniform float4 AfA < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float4 AfB < hidden = true; > = float4(0.0, 0.0, 0.0, 1.0);
uniform float AfTime < hidden = true; > = 0.0;
// ARROWFX-BEGIN (cleanroom/tests/bow_arrow_fx_test.cpp compiles the text between these marks and runs it on a software D3D11 device)
float AfHash(float3 p)
{
    p = frac(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}
float3 AfHash3(float i, float k)
{
    return float3(AfHash(float3(i, k, 1.3)), AfHash(float3(i, k, 5.7)), AfHash(float3(i, k, 9.1)));
}
// a smooth wobbling field, 0 - 1, from four sines (cheap: the march asks for it twice a step): domain-warped waves, no lattice
float AfNoise(float3 x)
{
    return 0.5 + 0.25 * (sin(x.x * 1.9 + sin(x.y * 2.3 + x.z * 1.1) * 1.6) + sin(x.y * 2.1 + sin(x.z * 2.7 + x.x * 0.9) * 1.6));
}
// the ray's nearest approach to a segment (from A along the unit u for L): the ray's distance t to it and the gap
void AfNearest(float3 ro, float3 rd, float3 A, float3 u, float L, out float t, out float gap)
{
    const float3 w0 = ro - A;
    const float b = dot(rd, u), d = dot(rd, w0), e = dot(u, w0);
    const float den = 1.0 - b * b;
    float s = den > 1e-4 ? (e - b * d) / den : 0.5 * L;
    s = clamp(s, 0.0, L);
    t = b * s - d;
    gap = length(w0 + rd * t - u * s);
}
// a soft point of light: the ray's squared gap to it, 0 for one behind the eye or hidden by what is nearer (sceneZ, in view depth; rdv the depth gained per unit of the ray)
float AfPoint(float3 ro, float3 rd, float3 P, float sigma, float sceneZ, float rdv)
{
    const float3 rel = P - ro;
    const float t = dot(rel, rd);
    if (t <= 0.0 || t * rdv > sceneZ) return 0.0;
    return exp(-(dot(rel, rel) - t * t) / (sigma * sigma));
}
// fire: flames that rise from the head and lick up above it, thin behind it. q the point's offset from the shaft (the head's, past it), sh how far behind the head it is
float3 AfFire(float3 p, float3 q, float3 B, float sh, float R, float t)
{
    const float sl = q.y * (q.y > 0.0 ? 0.45 : 1.6);                       // up the flame is long, down it is short
    const float re = sqrt(dot(q.xz, q.xz) + sl * sl);
    const float3 pn = p / R;
    const float n1 = AfNoise(pn * 1.3 + float3(0.0, -t * 2.2, 0.0));       // the pattern climbs: the noise is looked up lower as the time goes
    const float n2 = AfNoise(pn * 2.6 + float3(3.1, -t * 3.6, 1.7));
    const float head = exp(-sh / (2.0 * R));                                 // 1 at the head, thin behind it
    float d = saturate(1.0 - re / (R * (0.20 + 0.80 * head) * (0.65 + 0.7 * n1)));
    const float ty = clamp(p.y - B.y, 0.0, 2.0 * R);                         // the tongue above the head
    const float tw = 1.0 - ty / (2.0 * R);
    const float3 tv = float3(p.x - B.x, p.y - B.y - ty, p.z - B.z);
    d = max(d, saturate(1.0 - length(tv) / (R * (0.12 + 0.55 * tw) * (0.5 + 0.9 * n2))) * (0.55 + 0.8 * n1));
    const float h = d * d * (0.8 + 0.5 * n2) * (0.15 + 0.85 * head);           // (what burns behind the head is only a glow: no knots on the shaft)
    return float3(saturate(h * 2.2), saturate(h * h * 1.7), saturate(h * h * h * 1.2)) * 1.65;
}
// frost: a pale sheath that thickens toward the head, an edge of ice, a cold mist that falls
float3 AfFrost(float3 p, float3 q, float sh, float R, float t)
{
    const float r = length(q);
    const float3 pn = p / R;
    const float n1 = AfNoise(pn * 1.8 + float3(0.0, t * 0.8, 0.0));
    const float head = exp(-sh / (2.4 * R));
    const float rad = R * (0.18 + 0.82 * head) * (0.75 + 0.5 * n1);
    const float body = saturate(1.0 - r / rad);
    const float rim = pow(saturate(1.0 - abs(r / rad - 0.82) * 5.0), 2.0) * head;
    const float sm = q.y * (q.y > 0.0 ? 1.8 : 0.5);                         // the mist hangs below, it does not rise
    const float rm = sqrt(dot(q.xz, q.xz) + sm * sm);
    const float mist = smoothstep(0.3, 0.95, AfNoise(pn * 0.9 + float3(0.0, t * 0.6, 4.0))) * pow(saturate(1.0 - rm / (2.4 * R)), 2.0) * (0.3 + 0.7 * head);
    return float3(0.30, 0.62, 1.0) * body * body * 0.85 + float3(0.80, 0.95, 1.0) * (body * body * body * 0.5 + rim * 0.35) + float3(0.45, 0.70, 1.0) * mist * 0.22;
}
// arcane: a violet-blue glow thickening toward the head
float3 AfArcane(float3 p, float3 q, float sh, float R, float t)
{
    const float r = length(q);
    const float n = AfNoise(p / R * 2.4 + float3(0.0, 0.0, t * 4.0));
    const float head = exp(-sh / (2.0 * R));
    const float glow = saturate(1.0 - r / (R * (0.10 + 0.90 * head) * (0.8 + 0.4 * n)));
    return float3(0.45, 0.38, 1.0) * glow * glow * 1.3 + float3(0.8, 0.85, 1.0) * glow * glow * glow * glow * 0.9;
}
// every component a finite number (not NaN, not infinite): its exponent is not all ones
bool AfFinite(float4 v) { return all((asuint(v) & 0x7F800000u) != 0x7F800000u); }
float3 QuiverArrowFx(float3 c, float3 ro, float3 rd, float3 back, float sceneZ)
{
    // Numbers that are not numbers (a pose not read, a NaN from the hands' frame) draw nothing; every loop below has a fixed count,
    // so whatever comes in, the cost per pixel is bounded.
    // (the exponent's bits: the compiler may fold isnan and a NaN's comparisons away, the bits it cannot)
    if (!AfFinite(AfA) || !AfFinite(AfB) || !AfFinite(float4(ro, sceneZ)) || !AfFinite(float4(rd, AfTime))) return c;
    const float3 A = AfA.xyz, B = AfB.xyz;
    const float3 ab = B - A;
    const float L = length(ab);
    const float R = min(AfA.w, L);                                          // never bigger than the arrow itself (a wild size setting)
    if (!(R > 0.0) || L < 1e-3 || !(AfB.w > 0.0)) return c;
    const float3 u = ab / L;
    const float t = AfTime;
    const float3 C = B - u * R;                                             // the middle of the effect: the head, a little back along the shaft
    const float Rh = 3.8 * R;                                               // ... and how far it reaches
    const float tC = dot(C - ro, rd);
    if (tC <= 0.0) return c;                                                // (an arrow behind the eye)
    const float3 cr = C - ro - rd * tC;
    const float gapC = length(cr);
    float tS, gapS;
    AfNearest(ro, rd, A, u, L, tS, gapS);
    const bool nearHead = gapC < Rh, nearShaft = gapS < 0.9 * R && tS > 0.0;
    if (!nearHead && !nearShaft) return c;                                  // (most pixels stop here)
    const float rdv = max(dot(rd, -back), 1e-4);                            // view depth gained per unit along the ray
    float3 light = float3(0.0, 0.0, 0.0);
    if (nearHead)
    {   // the body: a short march through the sphere round the head
        const float span = sqrt(max(Rh * Rh - gapC * gapC, 0.0));
        const float t0 = max(tC - span, 0.02);
        const float dt = (tC + span - t0) / 10.0;
        float3 body = float3(0.0, 0.0, 0.0);
        [loop] for (int i = 0; i < 10; ++i)
        {
            const float ti = t0 + dt * ((float)i + 0.5);
            const float vis = saturate((sceneZ - ti * rdv) / (0.8 * R));   // something nearer than the point hides it (a soft edge)
            if (vis <= 0.0) continue;
            const float3 p = ro + rd * ti;
            const float s = clamp(dot(p - A, u), 0.0, L);
            const float3 q = p - (A + u * s);
            const float sh = L - s;
            float3 l;
            [branch] if (AfOn < 1.5) l = AfFire(p, q, B, sh, R, t);
            else if (AfOn < 2.5) l = AfFrost(p, q, sh, R, t);
            else l = AfArcane(p, q, sh, R, t);
            body += l * (vis * (1.0 - smoothstep(0.55 * Rh, Rh, length(p - C))));   // (fading out toward the sphere's edge: no seam)
        }
        light += body * (dt / R);
    }
    // the shaft's own line and the exact extras (sparks, crystals, glints)
    const float3 pS = ro + rd * tS;
    const float shaftVis = (nearShaft && tS * rdv <= sceneZ) ? (0.22 + 0.78 * exp(-(L - clamp(dot(pS - A, u), 0.0, L)) / (5.0 * R))) : 0.0;   // (a line along the shaft, brightest at the head)
    const float3 e1 = normalize(cross(u, abs(u.y) < 0.9 ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0)));
    const float3 e2 = cross(u, e1);
    [branch] if (AfOn < 1.5)
    {   // embers: eight sparks that rise from round the head, each its own rate and fade
        light += float3(1.0, 0.42, 0.08) * shaftVis * exp(-gapS * gapS / (0.02 * R * R)) * 0.55;
        [unroll] for (int k = 0; k < 8; ++k)
        {
            const float3 h = AfHash3((float)k, 3.0);
            const float ph = frac(t * (0.25 + 0.5 * h.x) + h.y);
            const float3 P = B + (e1 * (h.z * 2.0 - 1.0) + e2 * (h.x * 2.0 - 1.0)) * (1.2 * R) + float3(sin(t * 3.0 + h.y * 20.0) * 0.18 * R, ph * 3.0 * R, 0.0);
            light += float3(1.0, 0.62, 0.18) * AfPoint(ro, rd, P, (0.045 + 0.04 * h.z) * R, sceneZ, rdv) * sin(3.14159 * ph) * 2.4;
        }
    }
    else if (AfOn < 2.5)
    {   // crystals: seven short bright shards standing out of the head, and glints that twinkle
        light += float3(0.75, 0.93, 1.0) * shaftVis * exp(-gapS * gapS / (0.015 * R * R)) * 0.6;
        [unroll] for (int k = 0; k < 7; ++k)
        {
            const float3 h = AfHash3((float)k, 6.0);
            const float3 n = normalize((e1 * (h.x * 2.0 - 1.0) + e2 * (h.y * 2.0 - 1.0)) + u * (h.z * 1.2 - 0.3));
            const float3 S0 = B - u * (h.z * 1.7 * R) + n * (0.12 * R);
            const float len = (0.8 + 0.8 * h.x) * R;
            float ts, gs;
            AfNearest(ro, rd, S0, n, len, ts, gs);
            if (ts > 0.0 && ts * rdv <= sceneZ)
                light += float3(0.85, 0.97, 1.0) * exp(-gs * gs / (0.05 * R * 0.05 * R)) * (0.55 + 0.45 * sin(t * 3.0 + h.y * 30.0)) * 1.1;
        }
        [unroll] for (int j = 0; j < 8; ++j)
        {
            const float3 h = AfHash3((float)j, 8.0);
            const float3 P = B - u * (h.x * 2.4 * R) + (e1 * (h.y * 2.0 - 1.0) + e2 * (h.z * 2.0 - 1.0)) * (1.3 * R);
            light += float3(0.9, 0.98, 1.0) * AfPoint(ro, rd, P, 0.06 * R, sceneZ, rdv) * pow(0.5 + 0.5 * sin(t * 5.0 + h.x * 50.0), 3.0) * 2.6;
        }
    }
    else
    {   // arcane: a hot core along the whole shaft, and sparks circling it near the head
        const float flow = pow(0.5 + 0.5 * sin(dot(pS - A, u) / R * 3.0 - t * 10.0), 3.0);   // the energy runs up the shaft to the head
        light += float3(0.8, 0.86, 1.0) * shaftVis * exp(-gapS * gapS / (0.012 * R * R)) * (0.45 + 0.9 * flow) * 0.8;
        [unroll] for (int k = 0; k < 3; ++k)
        {
            const float a = t * 7.0 + (float)k * 2.094 + 0.7 * (float)k;
            const float along = (float)k * 0.9 * R;
            const float3 P = B - u * along + (e1 * cos(a) + e2 * sin(a)) * (0.5 * R);
            light += float3(0.72, 0.92, 1.0) * AfPoint(ro, rd, P, 0.08 * R, sceneZ, rdv) * 2.0;
        }
    }
    return 1.0 - (1.0 - c) * (1.0 - saturate(light * AfB.w));              // screen: adds light, never overbrights
}
// ARROWFX-END

// vrcam, native OpenXR with the eyes by turns and the other eye made on the GPU ([stereo] turn_warp): everything drawn here without the
// scene's depth (the labels, the wrist medallions, the bow's orbs, the hitboxes, the low-life vignette) is left out of the picture the
// warp moves - moved with the depth behind it, it showed twice in the eye made (the author, 2026-10-20) - and drawn after it, for each eye
// on its own picture, by D2R_Overlay / D2R_Overlay_R (the eye drawn this frame) and D2R_OverlayMade / D2R_OverlayMade_R (the eye made)
// below (vrcam render_technique). `made`: the picture is the eye made, and the scene's depth bound is the other eye's - nothing hides an
// orb there (never that depth: an orb on the wrist set against the other eye's hand showed twice, the author, 2026-10-20), or with
// OverlayMadeOn ([stereo] turn_overlay_depth) the depth the warp moved with it. It is the technique's, not a uniform: the eye made is the
// other one every frame, and ReShade writes an effect's uniforms over the one buffer at the next frame's effects while the GPU may still
// be drawing this frame's - per-eye flags that flipped every frame were read the next frame's way round, and the eye made's medallions
// were hidden by the other eye's hand after all: doubled, always, the labels (which read no depth) not (the author, 2026-10-20).
// [campfire] sparks: D2R VR Unleashed's (Kudlatytrue, MPL 2.0), in a file of its own beside this one; drawn in Phantom below.
#include "D2R_Campfire_Unleashed.fxh"
float OverlayDepth(float2 uv, int eye, bool made)
{
    if (made) return OverlayMadeOn ? tex2Dlod(OverlayMadeDepthSmp, float4(uv, 0, 0)).x : 0.0;
    return DepthWidth() < 16 ? 0.0 : DepthAt(UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv).x;
}
float3 Phantom(float4 pos, float2 uv, int eye, bool made)
{
    float3 c = tex2D(FogColorSmp, uv).rgb;
    [branch] if (HitboxOn) c = Hitboxes(c, pos.xy, eye);
    [branch] if (BeamOn)   // [hud] loot_beams: the pillars of light over the loot, in the game's depth
    {
        const float d = OverlayDepth(uv, eye, made);
        c = Beams(c, eye == 0 ? PhantomEye0 : PhantomEye1, PixelRayDir(pos.xy, eye), eye == 0 ? CamBack0 : CamBack1, d > 1e-6 ? NearPlane / d : 1e9);
    }
    [branch] if (PaOn) c = PointArc(c, pos.xy, eye);   // [gameplay] teleport_circle: the point skill's beam and ring
    [branch] if (OrbOn)   // the life and mana balls on the wrists: this eye's ray, the game's depth here
    {
        const float d = OverlayDepth(uv, eye, made);
        c = Orbs(c, eye == 0 ? PhantomEye0 : PhantomEye1, PixelRayDir(pos.xy, eye), eye == 0 ? CamBack0 : CamBack1, d > 1e-6 ? NearPlane / d : 1e9);
    }
    [branch] if (MercOn)   // the wounded merc: this eye's ray, the game's depth here
    {
        const float d = OverlayDepth(uv, eye, made);
        c = MercTint(c, eye == 0 ? PhantomEye0 : PhantomEye1, PixelRayDir(pos.xy, eye), eye == 0 ? CamBack0 : CamBack1, d > 1e-6 ? NearPlane / d : 1e9);
    }
    [branch] if (QvN > 0.5)   // the bow quiver's orbs: this eye's ray, the game's depth here
    {
        const float d = OverlayDepth(uv, eye, made);
        c = QuiverOrbs(c, eye == 0 ? PhantomEye0 : PhantomEye1, PixelRayDir(pos.xy, eye), eye == 0 ? CamBack0 : CamBack1, d > 1e-6 ? NearPlane / d : 1e9);
    }
    [branch] if (AfOn > 0.5)   // the nocked arrow's fire, frost or arcane glow: this eye's ray, the game's depth here
    {
        const float d = OverlayDepth(uv, eye, made);
        c = QuiverArrowFx(c, eye == 0 ? PhantomEye0 : PhantomEye1, PixelRayDir(pos.xy, eye), eye == 0 ? CamBack0 : CamBack1, d > 1e-6 ? NearPlane / d : 1e9);
    }
    [branch] if (SparkOn) c = Sparks(c, eye, PixelRayDir(pos.xy, eye), eye == 0 ? CamBack0 : CamBack1, OverlayDepth(uv, eye, made));   // [campfire] the fire's sparks
    if (PhantomOn) c = Segment(c, pos.xy, PhantomA, PhantomB, eye, float3(1.0, 0.05, 0.05));
    if (BoneOn) {
        c = Segment(c, pos.xy, BoneO, BoneX, eye, float3(0.1, 1.0, 0.1));
        c = Segment(c, pos.xy, BoneO, BoneY, eye, float3(0.2, 0.4, 1.0));
        c = Segment(c, pos.xy, BoneO, BoneZ, eye, float3(1.0, 0.9, 0.1));
    }
    if (DbgOn) {
        [loop] for (int i = 0; i < 4; ++i)
            if (i < (int)DbgSegN) c = Segment(c, pos.xy, DbgSegA[i].xyz, DbgSegB[i].xyz, eye, DbgSegC[i].rgb);
        [loop] for (int j = 0; j < 6; ++j)
            if (j < (int)DbgBallN) c = Ball(c, pos.xy, DbgBall[j].xyz, DbgBall[j].w, DbgBallC[j].rgb, DbgBallC[j].w, eye);
    }
    return c;
}
// vrcam [hud] low_hp_vignette (vr/low_hp.h, native OpenXR first person only): the edges of the picture tinted deep
// red while the hero's life is low, the tint beating like a heart. A colour over the picture and nothing else - it
// never scales or moves the picture, and the middle of it (inside LowHpShape.x) is not touched. vrcam works out
// the opacity, the shape and the colour on the CPU from the real time and the settings, once a pair, so both eyes
// beat together; LowHpAlpha = 0 (the default, and all vrcam sends while the setting is off or the life is fine) is
// the picture bit for bit. The size is an angle of the view: LowHpFov is the picture's half-extent as tangents of
// the view's half-angle (the headset's field of view), so "the middle 60% stays clear" is 60% of the angle on any
// headset; 0 = not known, and the picture's own proportions are used.
// Not a pass of its own - that would copy the whole picture once more per eye every frame: it rides on the last
// pass that already reads the picture (the debug lines' one, below), after everything else of the interface.
uniform float LowHpAlpha < hidden = true; > = 0.0;                                       // how much of the colour at the edge now, 0 = off
uniform float4 LowHpShape < hidden = true; > = float4(0.50, 1.10, 2.5, 0.0);             // inner radius, outer radius, roundness
uniform float3 LowHpColor < hidden = true; > = float3(0.30, 0.005, 0.005);               // deep red
uniform float2 LowHpFov < hidden = true; > = float2(0.0, 0.0);                           // half the picture's width and height as tangents of the view's half-angle, 0 = unknown
// LOWHP-BEGIN (cleanroom/tests/low_hp_test.cpp compiles the text between these marks and runs it against vr/low_hp.h's Apply)
float3 LowHp(float3 c, float2 uv)
{
    [branch] if (LowHpAlpha <= 0.0) return c;
    float2 p = abs(uv * 2.0 - 1.0);
    if (LowHpFov.x > 0.0 && LowHpFov.y > 0.0)
        p = atan(p * LowHpFov) / atan(LowHpFov);   // each axis as the angle it looks at (0 - 1 of the view's half-angle)
    const float r = pow(pow(p.x, LowHpShape.z) + pow(p.y, LowHpShape.z), 1.0 / LowHpShape.z);
    const float k = saturate(LowHpAlpha) * smoothstep(LowHpShape.x, LowHpShape.y, r);
    return k > 0.0 ? lerp(c, LowHpColor, k) : c;
}
// LOWHP-END
// vrcam [hud] low_mp_vignette (vr/low_mp.h, native OpenXR first person only): a deep blue band rising from the BOTTOM edge while the
// hero's mana is low, beating like the life's red (its own rate, vr/low_hp_eq.h). Only the bottom, so the red all round stays readable:
// the passes lay the blue first and the life's red over it (LowHp(LowMp(...))). LowMpAlpha = 0 (the default, all vrcam sends while it is
// off or the mana is fine) is the picture bit for bit. LowMpShape: where it starts and where it is full, in parts of the view's vertical
// angle from the middle row (1 = the bottom edge's middle), and z the half-height as a tangent of the view (0 = the picture's own v).
uniform float LowMpAlpha < hidden = true; > = 0.0;                                       // how much of the blue at the bottom edge now, 0 = off
uniform float4 LowMpShape < hidden = true; > = float4(0.75, 1.10, 0.0, 0.0);             // inner, outer, tan of the half-height
uniform float3 LowMpColor < hidden = true; > = float3(0.01, 0.07, 0.36);                 // deep mana blue
// LOWMP-BEGIN (cleanroom/tests/low_mp_test.cpp compiles the text between these marks and runs it against vr/low_mp.h's Apply)
float3 LowMp(float3 c, float2 uv)
{
    [branch] if (LowMpAlpha <= 0.0) return c;
    float y = max(0.0, uv.y * 2.0 - 1.0);
    if (LowMpShape.z > 0.0)
        y = atan(y * LowMpShape.z) / atan(LowMpShape.z);   // the angle it looks at (0 - 1 of the view's half-height)
    const float k = saturate(LowMpAlpha) * smoothstep(LowMpShape.x, LowMpShape.y, y);
    return k > 0.0 ? lerp(c, LowMpColor, k) : c;
}
// LOWMP-END
float3 PS_Phantom(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return OverlaysApart ? tex2D(FogColorSmp, uv).rgb : LowHp(LowMp(Phantom(pos, uv, 0, false), uv), uv); }
float3 PS_PhantomR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return OverlaysApart ? tex2D(FogColorSmp, uv).rgb : LowHp(LowMp(Phantom(pos, uv, 1, false), uv), uv); }

float3 PS_GameHud(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return OverlaysApart ? tex2D(FogColorSmp, uv).rgb : GameHud(uv, 1.0, LayerOwnEye ? 1.0 : 0.0); }
float3 PS_GameHudR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return OverlaysApart ? tex2D(FogColorSmp, uv).rgb : GameHud(uv, -1.0, LayerOwnEye ? -1.0 : 0.0); }
// D2R_Overlay / D2R_Overlay_R: the same, always drawn (OverlaysApart is what leaves them out of the techniques above)
float3 PS_OvHud(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return Hud(uv, HudShift); }
float3 PS_OvHudR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return Hud(uv, -HudShift); }
// (eyes by turns: the layer laid out for the eye drawn - this eye in D2R_Overlay(_R), the other one in D2R_OverlayMade(_R): PlateTurnH)
float3 PS_OvGameHud(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return GameHud(uv, 1.0, 1.0); }
float3 PS_OvGameHudR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return GameHud(uv, -1.0, -1.0); }
float3 PS_OvMadeGameHud(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return GameHud(uv, 1.0, -1.0); }
float3 PS_OvMadeGameHudR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return GameHud(uv, -1.0, 1.0); }
float3 PS_OvPhantom(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return LowHp(LowMp(Phantom(pos, uv, 0, false), uv), uv); }
float3 PS_OvPhantomR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return LowHp(LowMp(Phantom(pos, uv, 1, false), uv), uv); }
float3 PS_OvMadePhantom(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return LowHp(LowMp(Phantom(pos, uv, 0, true), uv), uv); }
float3 PS_OvMadePhantomR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return LowHp(LowMp(Phantom(pos, uv, 1, true), uv), uv); }

// The frame's stamp for FlatVR: when vrcam built this frame's view, and so
// which head pose it is drawn for. 48 black/white pixels at the right end of
// the bottom row - 8 magic bits (0xB2), the 32-bit stamp, 8 check bits (the
// stamp's bytes xor'ed) - which FlatVR reads from the very texture it shows
// and paints over. A stamp in shared memory ran ahead of the GPU copy of the
// picture by a frame or two, so the screen sat at the wrong head pose.
uniform bool StampOn < hidden = true; > = false;
uniform uint FrameStamp0 < hidden = true; > = 0;   // the left eye's, and the right eye's
uniform uint FrameStamp1 < hidden = true; > = 0;

float3 Stamp(float4 pos, float2 uv, uint stamp)
{
    const float3 c = tex2D(FogColorSmp, uv).rgb;
    const int x = int(pos.x), y = int(pos.y);
    const int i = x - (BUFFER_WIDTH - 48);
    if (!StampOn || y != BUFFER_HEIGHT - 1 || i < 0) return c;
    const uint sum = (stamp ^ (stamp >> 8) ^ (stamp >> 16) ^ (stamp >> 24)) & 0xFFu;
    uint bit;
    if (i < 8) bit = (0xB2u >> uint(i)) & 1u;
    else if (i < 40) bit = (stamp >> uint(i - 8)) & 1u;
    else bit = (sum >> uint(i - 40)) & 1u;
    return bit != 0u ? float3(1.0, 1.0, 1.0) : float3(0.0, 0.0, 0.0);
}
float3 PS_Stamp(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return Stamp(pos, uv, FrameStamp0); }
float3 PS_StampR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return Stamp(pos, uv, FrameStamp1); }

// The table (vrcam's VR view F5): the game's view from above in a Meta Quest
// over passthrough. The headset keys by brightness (the bridge's Blend
// passthrough: what is darker than a threshold, ~0.012, shows the room) -
// brightness, not a colour key: the video keeps it at full resolution, a
// colour at half (4:2:0) and with a fringe. So the void round the world is
// made exactly black, and everything of the game is lifted to at least
// TableFloor, so its own shadows and night are never cut. The void is the
// pixel and its neighbours two pixels out with no depth AND dark - what the
// interface draws over the void is bright and stays.
uniform bool TableKeyOn < hidden = true; > = false;
uniform float TableFloor < hidden = true; > = 0.05;   // vrcam, [table] floor: how far off black the game is lifted
// vrcam, [table] background: what the void is filled with - black for the bridge's
// brightness key, or a chroma key colour (pure green...) for Virtual Desktop's own.
uniform float3 TableBackground < hidden = true; > = float3(0.0, 0.0, 0.0);

// The diorama's edge: a pixel whose ground point - straight down from what it
// shows, so a wall at the edge stays whole - is outside the game's own view
// (times TableBounds) is the void too. vrcam: this eye's ray (SkyProj, Cam*),
// its eye less the hero, the game's view x projection by columns, the hero.
uniform bool TableBoundsOn < hidden = true; > = false;
uniform float TableBounds < hidden = true; > = 1.0;
uniform float3 TableEye0 < hidden = true; > = float3(0.0, 0.0, 0.0);
uniform float3 TableEye1 < hidden = true; > = float3(0.0, 0.0, 0.0);
uniform float4 TableGameX < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float4 TableGameY < hidden = true; > = float4(0.0, 0.0, 0.0, 0.0);
uniform float4 TableGameW < hidden = true; > = float4(0.0, 0.0, 0.0, 1.0);
uniform float3 TableHero < hidden = true; > = float3(0.0, 0.0, 0.0);
uniform float2 TableTurn < hidden = true; > = float2(1.0, 0.0);   // [table] turn as cos, sin: the world turned under the board

bool OutsideTable(float2 uv, float d, int eye)
{
    if (!TableBoundsOn || d <= 0.0) return false;
    const float2 ndc = float2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    const float4 sp = eye == 0 ? SkyProj0 : SkyProj1;
    const float3 v = float3((ndc.x + sp.z) / sp.x, (ndc.y + sp.w) / sp.y, -1.0);
    const float3 off = eye == 0 ? v.x * CamRight0 + v.y * CamUp0 + v.z * CamBack0
                                : v.x * CamRight1 + v.y * CamUp1 + v.z * CamBack1;
    // reverse-Z with an infinite far plane: depth = near / distance along the view
    float3 p = (eye == 0 ? TableEye0 : TableEye1) + off * (NearPlane / d);
    p.y = 0.0;   // the ground under it, at the hero's feet
    // the board stays where it was put while the world turns under it: undo the turn
    p = float3(p.x * TableTurn.x - p.z * TableTurn.y, 0.0, p.x * TableTurn.y + p.z * TableTurn.x);
    const float4 w = float4(p + TableHero, 1.0);
    const float cw = dot(w, TableGameW);
    if (cw <= 1e-5) return true;
    const float2 g = float2(dot(w, TableGameX), dot(w, TableGameY)) / cw;
    return max(abs(g.x), abs(g.y)) > TableBounds;
}

float3 TableKey(float2 uv, int eye)
{
    const float3 c = tex2D(FogColorSmp, uv).rgb;
    if (!TableKeyOn || DepthWidth() < 16) return c;
    // The toolbar and the map drawn back (PS_GameHud, [hud_floor]) are never the void,
    // wherever bar_x / bar_y put them - over the room or past the board's edge: kept,
    // their dark lifted like the game's so the headset's key does not cut them.
    [branch] if (GameBarOn || GameMapOn)
    {
        if (GamePieces(uv, eye == 0 ? 1.0 : -1.0).a < 0.5)
            return max(c, float3(TableFloor, TableFloor, TableFloor));
    }
    // The names over items and monsters likewise ([hud_floor] labels_*), taken out to be
    // faded or left in the picture: their letters are never the void, wherever the board's
    // edge or no depth below would key them. A box alone keys like any dark (2026-10-06).
    if (InterfaceLit(uv, eye == 0 ? 1.0 : -1.0))
        return max(c, float3(TableFloor, TableFloor, TableFloor));
    const float2 duv = UpsideDown ? float2(uv.x, 1.0 - uv.y) : uv;
    const float2 px = 2.0 * float2(BUFFER_RCP_WIDTH, BUFFER_RCP_HEIGHT);
    float d = DepthAt(duv).x;
    d = max(d, DepthAt(duv + float2(px.x, 0)).x);
    d = max(d, DepthAt(duv - float2(px.x, 0)).x);
    d = max(d, DepthAt(duv + float2(0, px.y)).x);
    d = max(d, DepthAt(duv - float2(0, px.y)).x);
    const float top = max(c.r, max(c.g, c.b));
    // Nothing drawn here. Dark: the void. Bright: the interface, or something drawn
    // without depth - rain (kept: "it does not get in the way") and grass at the end of
    // the drawn ground, which stood in the room as a strip past the board's edge
    // (2026-10-05). The grass stands on ground a few pixels below it, and that ground
    // is off the board; rain over the void has nothing near below it.
    if (d <= 0.0) {
        // (the interface's letters were kept above; its dark - a label's box - keys as before)
        if (IsHud(uv)) return c;
        if (top < 0.08) return TableBackground;
        const float down = UpsideDown ? -BUFFER_RCP_HEIGHT : BUFFER_RCP_HEIGHT;
        // the nearest drawn pixel 2, 4 ... 64 pixels down (no return inside: the loop must unroll)
        float hitOff = 0.0, hitD = 0.0;
        [unroll] for (int k = 1; k <= 6; ++k) {
            const float off = exp2((float)k);
            const float dd = DepthAt(duv + float2(0.0, down * off)).x;
            const bool take = hitD <= 0.0 && dd > 0.0;
            hitOff = take ? off : hitOff;
            hitD = take ? dd : hitD;
        }
        if (hitD > 0.0 && OutsideTable(uv + float2(0.0, BUFFER_RCP_HEIGHT * hitOff), hitD, eye)) return TableBackground;
        return c;
    }
    // A pixel with no depth of its own beside one that has it (the foam and glints
    // along the far water's edge) is tested at its neighbour's depth: at its own,
    // zero, it was never outside and stood on the black at the horizon (2026-10-05).
    const float dc = DepthAt(duv).x;
    if (OutsideTable(uv, dc > 0.0 ? dc : d, eye)) return TableBackground;
    return top < TableFloor ? max(c, float3(TableFloor, TableFloor, TableFloor)) : c;
}
float3 PS_TableKey(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return TableKey(uv, 0); }
float3 PS_TableKeyR(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return TableKey(uv, 1); }

// The left eye's frames (and mono). vrcam keeps one of the two on: before
// each present, the one of the eye that present is for.
technique D2R_DepthFog <
    ui_tooltip = "Distance fog and sky for D2R with the vrcam plugin (reads raw reverse-Z depth). Left eye / mono.";
>
{
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudCopy; RenderTarget = HudCurTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudMask; RenderTarget = HudMaskTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidFog; RenderTarget = VoidFogTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidFogBlurH; RenderTarget = VoidFogTmpTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidFogBlurV; RenderTarget = VoidFogTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Fire; RenderTarget = FireTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TorchCands; RenderTarget = TorchCandTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TorchMerge; RenderTarget = TorchTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TorchStore; RenderTarget = TorchOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidGlow8; RenderTarget = VoidGlow8Tex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidGlow32; RenderTarget = VoidGlow32Tex; }
    pass { ComputeShader = CS_RecordHeights<16, 16>; DispatchSizeX = BUFFER_WIDTH / 16 + 1; DispatchSizeY = BUFFER_HEIGHT / 16 + 1; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HMapMerge; RenderTarget = HMapTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HMapStore; RenderTarget = HMapOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_SupMerge; RenderTarget = SupTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_SupStore; RenderTarget = SupOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HMapGenStore; RenderTarget = HMapGenTex; }
    pass { ComputeShader = CS_ClearHeights<8, 8>; DispatchSizeX = 8; DispatchSizeY = 8; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Peaks; RenderTarget = PeakTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSeeds; RenderTarget = DomeSeedTex; }
#if D2R_FOG_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogMin; RenderTarget = FogMinTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogSeen; RenderTarget = FogSeenTex; }
#endif
#if D2R_DOME_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSum; RenderTarget = DomeSumTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSeen; RenderTarget = DomeSeenTex; }
#endif
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DepthFog; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DistBlurH; RenderTarget = DistBlurTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DistBlurV; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FovBlurH; RenderTarget = FovBlurTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FovBlurV; }
#if D2R_DOME_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSeenStore; RenderTarget = DomeSeenOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSumStore; RenderTarget = DomeSumOldTex; }
#endif
#if D2R_FOG_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogSeenStore; RenderTarget = FogSeenOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogMinStore; RenderTarget = FogMinOldTex; }
#endif
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Hud; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_GameHud; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Phantom; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudStore; RenderTarget = HudPrevTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudMaskStore; RenderTarget = HudMaskOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TableKey; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Stamp; }
}

technique D2R_DepthFog_R <
    ui_tooltip = "The same for the right eye's frames in AFR stereo; vrcam switches between the two.";
>
{
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudCopy; RenderTarget = HudCurTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudMask; RenderTarget = HudMaskTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidFog; RenderTarget = VoidFogTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidFogBlurH; RenderTarget = VoidFogTmpTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidFogBlurV; RenderTarget = VoidFogTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Fire; RenderTarget = FireTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TorchCandsR; RenderTarget = TorchCandTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TorchMergeR; RenderTarget = TorchTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TorchStore; RenderTarget = TorchOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidGlow8; RenderTarget = VoidGlow8Tex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_VoidGlow32; RenderTarget = VoidGlow32Tex; }
    pass { ComputeShader = CS_RecordHeightsR<16, 16>; DispatchSizeX = BUFFER_WIDTH / 16 + 1; DispatchSizeY = BUFFER_HEIGHT / 16 + 1; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HMapMerge; RenderTarget = HMapTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HMapStore; RenderTarget = HMapOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_SupMerge; RenderTarget = SupTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_SupStore; RenderTarget = SupOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HMapGenStore; RenderTarget = HMapGenTex; }
    pass { ComputeShader = CS_ClearHeights<8, 8>; DispatchSizeX = 8; DispatchSizeY = 8; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_Peaks; RenderTarget = PeakTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSeeds; RenderTarget = DomeSeedTex; }
#if D2R_FOG_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogMinR; RenderTarget = FogMinTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogSeenR; RenderTarget = FogSeenTex; }
#endif
#if D2R_DOME_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSumR; RenderTarget = DomeSumTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSeenR; RenderTarget = DomeSeenTex; }
#endif
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DepthFogR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DistBlurHR; RenderTarget = DistBlurTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DistBlurV; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FovBlurH; RenderTarget = FovBlurTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FovBlurV; }
#if D2R_DOME_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSeenStore; RenderTarget = DomeSeenOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_DomeSumStore; RenderTarget = DomeSumOldTex; }
#endif
#if D2R_FOG_MEASURE
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogSeenStore; RenderTarget = FogSeenOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_FogMinStore; RenderTarget = FogMinOldTex; }
#endif
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_GameHudR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_PhantomR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudStore; RenderTarget = HudPrevTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_HudMaskStore; RenderTarget = HudMaskOldTex; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_TableKeyR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_StampR; }
}

// Eyes by turns with the other eye made on the GPU (OverlaysApart): what has no depth of the scene, drawn after the warp on each eye's own
// picture - never on by themselves: vrcam renders them (render_technique). D2R_Overlay / D2R_Overlay_R for the eye drawn this frame (the
// left / right eye's picture, its own depth), D2R_OverlayMade / D2R_OverlayMade_R for the eye made (nothing of the scene hides them there,
// or its moved depth: OverlayDepth).
technique D2R_Overlay < hidden = true; enabled = false; ui_tooltip = "vrcam's eyes by turns: the overlays of the left eye's picture (drawn by vrcam)."; >
{
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvHud; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvGameHud; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvPhantom; }
}
technique D2R_Overlay_R < hidden = true; enabled = false; ui_tooltip = "vrcam's eyes by turns: the overlays of the right eye's picture (drawn by vrcam)."; >
{
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvHudR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvGameHudR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvPhantomR; }
}
technique D2R_OverlayMade < hidden = true; enabled = false; ui_tooltip = "vrcam's eyes by turns: the overlays of the left eye's picture when it is the one made (drawn by vrcam)."; >
{
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvHud; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvMadeGameHud; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvMadePhantom; }
}
technique D2R_OverlayMade_R < hidden = true; enabled = false; ui_tooltip = "vrcam's eyes by turns: the overlays of the right eye's picture when it is the one made (drawn by vrcam)."; >
{
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvHudR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvMadeGameHudR; }
    pass { VertexShader = VS_Fullscreen; PixelShader = PS_OvMadePhantomR; }
}
