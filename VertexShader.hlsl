#include "ShaderInterface.hlsli"

cbuffer VS_constant_buffer
{
	float4x4 ViewProjection;
};

VS_OUTPUT main(int texture_ID : TEXID, int lighting_mode : LIGHTING, float2 position : POSITION, float4 color : COLOR, float2 uv_diffuse : UVDIFF, float2 uv_glow : UVGLOW)
{
	VS_OUTPUT output;

	output.texture_ID = texture_ID;
	output.lighting_mode = lighting_mode;
	output.position = position;

	output.color = color;

	output.uv_diffuse = uv_diffuse;
	output.uv_glow = uv_glow;

	// DirectXMath uploads row-major bytes to a column-major cbuffer. Restore the row-vector transform.
	output.SS_position = mul(float4(position.x, position.y, 0.0, 1.0), transpose(ViewProjection));

	return output;
}