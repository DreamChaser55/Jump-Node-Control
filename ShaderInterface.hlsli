#define JNC_MAX_LIGHTS 1024
#define JNC_TEXTURE_SLOTS 32

#ifndef __cplusplus
struct VS_OUTPUT
{
	nointerpolation int texture_ID : TEXID;
	nointerpolation int lighting_mode : LIGHTING;
	float2 position : POSITIONW;

	float4 color : COLOR;

	float2 uv_diffuse : UVDIFF;
	float2 uv_glow : UVGLOW;

	float4 SS_position : SV_POSITION;		// screen space position of the vertex: x, y, z-buffer, w-buffer
};
#endif
