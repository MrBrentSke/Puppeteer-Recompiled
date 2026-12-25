Texture2D rsx_tex0 : register(t0); Texture2D rsx_tex1 : register(t1); Texture2D rsx_tex2 : register(t2); Texture2D rsx_tex3 : register(t3);
Texture2D rsx_tex4 : register(t4); Texture2D rsx_tex5 : register(t5); Texture2D rsx_tex6 : register(t6); Texture2D rsx_tex7 : register(t7);
SamplerState rsx_samp[16] : register(s0);
cbuffer PSConstants : register(b1) { float4 c[20]; };
struct PSInput { float4 position:SV_POSITION; float4 t0:TEXCOORD0; };
float diepte(float2 uv) { uint w, h; rsx_tex1.GetDimensions(w, h); int2 p = clamp(int2(uv * float2(w, h)), int2(0, 0), int2(w - 1, h - 1)); float4 v = rsx_tex1.Load(int3(p, 0)); return dot(floor(v.gb * 255.0 + 0.5), float2(256.0, 1.0)) / 65535.0 * c[1].x + c[1].y; }
float3 plek(float2 uv, float z) { return float3(2.0 * z * c[0].z * (uv.x - 0.5), 2.0 * z * c[0].w * (0.5 - uv.y), -z); }
float3 richting(float2 uv) { float3 n = rsx_tex2.SampleLevel(rsx_samp[2], uv, 0.0).xyz * 2.0 - 1.0; return n / max(length(n), 1e-3); }
float2 scherm(float3 p) { return float2(0.5 + p.x / (-p.z * 2.0 * c[0].z), 0.5 - p.y / (-p.z * 2.0 * c[0].w)); }
float ruis(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
float3 lin(float3 k) { return pow(max(k, 0.0), 2.2); }
