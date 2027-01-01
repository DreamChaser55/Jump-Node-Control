#include "ShaderInterface.hlsli"

struct Light
{
	float3 diffuse;
	float falloff_exp;

	float2 position1;
	float2 position2;

	float direction;
	float cone_exp;
	float type;
	float padding;
};

cbuffer PS_constant_buffer
{
	Light Lights[JNC_MAX_LIGHTS];
	int4 number_of_active_lights; //only the first int is used, the rest is padding
};

Texture2D textures[JNC_TEXTURE_SLOTS] : register(t0);
SamplerState ObjSamplerState;

float4 texture_sample(int id, float2 texcoord)
{
	// Shader Model 5 requires a literal texture index in each compiled sampling instruction.
	[unroll]
	for (int slot = 0; slot < JNC_TEXTURE_SLOTS; ++slot)
	{
		if (slot == id) return textures[slot].Sample(ObjSamplerState, texcoord);
	}
	return float4(1, 0, 1, 1);
}

float dist_to_segment(float2 start, float2 end, float2 sample_pos)
{
	float2 segment = end - start;
	float squared = dot(segment, segment);
	if (squared == 0.0) return distance(start, sample_pos);
	float t = saturate(dot(sample_pos - start, segment) / squared);
	return distance(sample_pos, start + t * segment);
}

// Treat a light as a one-meter source. Attenuation stays finite throughout its core.
float attenuation(float distance_to_light, float exponent)
{
	return pow(max(1.0, distance_to_light), -exponent);
}

float4 main(VS_OUTPUT input) : SV_TARGET
{
	if (input.texture_ID < 0 || input.texture_ID >= JNC_TEXTURE_SLOTS) return float4(1, 0, 1, 1);
	float4 texture_diffuse = texture_sample(input.texture_ID, input.uv_diffuse); // sample texture
	texture_diffuse *= input.color;	// diffuse vertex colors

	if (input.lighting_mode == 1)	// NO lighting (Background, HUD)
	{
		return texture_diffuse;
	}
	else //lighting
	{
		float4 final_pixel_color = {0.0, 0.0, 0.0, texture_diffuse.w};

		for (int i = 0; i < number_of_active_lights.x; ++i)		// go over Lights
		{
			switch (int(Lights[i].type))
			{
				case 0: // point light
				{
					float4 light_diffuse = {Lights[i].diffuse.x, Lights[i].diffuse.y, Lights[i].diffuse.z, 0.0};

					float2 LightToPixelVector = Lights[i].position1 - input.position;
					float intensity_factor = attenuation(length(LightToPixelVector), Lights[i].falloff_exp);

					// diffuse light contribution
					float4 light_diffuse_to_pixel = min(light_diffuse * intensity_factor, 16.0);

					final_pixel_color += max(texture_diffuse * light_diffuse_to_pixel, 0.0);
				}
				break;

				case 1: // tube light
				{
					float4 light_diffuse = {Lights[i].diffuse.x, Lights[i].diffuse.y, Lights[i].diffuse.z, 0.0};

					float distance_to_tube = dist_to_segment(Lights[i].position1, Lights[i].position2, input.position);
					float intensity_factor = attenuation(distance_to_tube, Lights[i].falloff_exp);

					// diffuse light contribution
					float4 light_diffuse_to_pixel = min(light_diffuse * intensity_factor, 16.0);

					final_pixel_color += max(texture_diffuse * light_diffuse_to_pixel, 0.0);
				}
				break;

				case 2: // spotlight
				{

					float2 LightToPixelVector = Lights[i].position1 - input.position;

					float range = length(LightToPixelVector);
					float2 axis = float2(cos(Lights[i].direction), sin(Lights[i].direction));
					// At the source there is no preferred direction. Use full cone intensity.
					float cone = 1.0;
					if (range > 0.0 && Lights[i].cone_exp > 0.0)
					{
						float cosine = dot(-LightToPixelVector / range, axis);
						cone = pow(saturate(0.5 * (cosine + 1.0)), Lights[i].cone_exp);
					}
					float intensity_factor = attenuation(range, Lights[i].falloff_exp) * cone;
					float4 light_diffuse_to_pixel = float4(min(Lights[i].diffuse * intensity_factor, 16.0), 0.0);

					final_pixel_color += max(texture_diffuse * light_diffuse_to_pixel, 0.0);
				}
				break;
			}

		}

		if (input.uv_glow.x >= 0) // glowmap
		{
			float4 glow = texture_sample(input.texture_ID, input.uv_glow);
			return final_pixel_color + float4(glow.x, glow.y, glow.z, 0.0f);
		}
		else // no glowmap
		{
			return final_pixel_color;
		}
	}
}