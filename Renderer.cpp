#include "Engine.h"

ComPtr<ID3D11ShaderResourceView> load_texture(const fs::path& path, Vector2i expected)
{
	ComPtr<ID3D11Resource> resource;
	ComPtr<ID3D11ShaderResourceView> view;
	check_hresult(DirectX::CreateWICTextureFromFile(D3D11_Device.Get(), D3D11_Device_Context.Get(),
		path.c_str(), resource.GetAddressOf(), view.GetAddressOf()), "Loading " + path_text(path));

	ComPtr<ID3D11Texture2D> texture;
	check_hresult(resource.As(&texture), "Reading texture size for " + path_text(path));
	D3D11_TEXTURE2D_DESC desc{};
	texture->GetDesc(&desc);
	if (desc.Width != static_cast<UINT>(expected.x) || desc.Height != static_cast<UINT>(expected.y))
		throw std::runtime_error(format("{} is {}x{}, expected {}x{}", path_text(path),
			desc.Width, desc.Height, expected.x, expected.y));
	return view;
}

int next_texture_slot()
{
	const auto count = Texture_Atlases.size() + Animated_Textures.size();
	if (count >= TEXTURE_SLOTS) throw std::runtime_error("Pixel shader texture slots exhausted");
	return static_cast<int>(count);
}

void bind_textures()
{
	array<ID3D11ShaderResourceView*, TEXTURE_SLOTS> slots{};
	auto bind = [&](const auto& texture) {
		if (texture.id < 0 || texture.id >= TEXTURE_SLOTS || slots[texture.id] || !texture.resource_view)
			throw std::runtime_error("Invalid texture binding for " + texture.name);
		slots[texture.id] = texture.resource_view.Get();
	};
	for (const auto& texture : Texture_Atlases) bind(texture);
	for (const auto& texture : Animated_Textures) bind(texture);
	D3D11_Device_Context->PSSetShaderResources(0, TEXTURE_SLOTS, slots.data());
}

// Approximate the visible part of a circle to within a quarter pixel. A fixed
// segment count would place the apparent edge of an AU-sized circle kilometres away.
vector<Vector2d> visible_circle_vertices(Vector2d center, double radius)
{
	if (!(radius > 0) || !std::isfinite(radius)) return {};
	const double zoom = camera.get_zoom();
	const double view_radius = camera.view_size_world.get_length() / 2 + zoom;
	const auto toward_camera = camera.position - center;
	const double distance = toward_camera.get_length();
	const double gap = std::abs(distance - radius);
	if (gap > view_radius) return {};

	// Bound the viewport by a disk. The half-angle identity avoids subtracting
	// nearly equal squared radii when zoomed into a tiny part of a huge ring.
	const bool full = distance + radius <= view_radius;
	double half_arc = PI;
	Vector2d axis{1, 0};
	if (!full)
	{
		axis = toward_camera / distance;
		const double sine_sq = (view_radius - gap) * (view_radius + gap) / (4 * distance * radius);
		half_arc = 2 * std::asin(std::sqrt(std::clamp(sine_sq, 0., 1.)));
	}

	// Chord error is at most radius * step^2 / 8. Only tessellate the visible arc.
	const double max_step = std::min(TAU / 12., std::sqrt(2 * zoom / radius));
	const int count = std::max(1, int(std::ceil(2 * half_arc / max_step)));
	const auto tangent = axis.get_perpendicular_left();
	auto vertex = [&](double angle) {
		return center + (axis * std::cos(angle) + tangent * std::sin(angle)) * radius;
	};
	vector<Vector2d> vertices;
	vertices.reserve(2 * count);
	auto previous = vertex(-half_arc);
	for (int i = 1; i <= count; ++i)
	{
		const auto next = full && i == count ? vertices.front() : vertex(half_arc * (2. * i / count - 1));
		vertices.push_back(previous);
		vertices.push_back(next);
		previous = next;
	}
	return vertices;
}

// converts collision polygon from texture coordinates (positive integers, topleft corner is (0, 0) )
// to sprite coordinates (signed doubles from -0.5 to 0.5, center of the sprite is (0.0, 0.0) )
vector<Vector2d> CollisionPolygonToSpriteCoords(const vector<Vector2d>& polygon_arg, Vector2d texture_size_arg)
{
	vector<Vector2d> Result;

	Result.reserve(polygon_arg.size());

	for (const Vector2d& coord : polygon_arg)
	{
		Result.emplace_back((coord.x / texture_size_arg.x) - 0.5,
							(coord.y / texture_size_arg.y) - 0.5);
	}

	return Result;
}

// sprite coords are from -0.5 to 0.5
Vector2d WorldToSpriteCoords(const Vector2d& world_point, Sprite& sprite)
{
	// Subtract the astronomical translation while both positions are in the
	// same coordinate frame. Rotate and scale only the remaining small offset.
	return transform_displacement(world_point - sprite.getPosition(), sprite.getInverseTransformation());
}

// sprite coords are from -0.5 to 0.5
Vector2d SpriteToWorldCoords(const Vector2d& sprite_point, Sprite& sprite)
{
	return transform_point(sprite_point, sprite.getTransformation());
}

// screen coords are from -1.0 to 1.0
Vector2f WorldToScreenCoords(Vector2d world_point)
{
	world_point -= camera.position;
	return Vector2f(world_point.x / (camera.get_zoom() * double(screen_resolution.x) * 0.5),
					world_point.y / (camera.get_zoom() * double(screen_resolution.y) * 0.5));
}

// screen coords are from -1.0 to 1.0
Vector2d ScreenToWorldCoords(Vector2f screen_point)
{
	return (Vector2d(screen_point.x * float(screen_resolution.x),
					 screen_point.y * float(screen_resolution.y)) * camera.get_zoom() * 0.5) + camera.position;
}

// returns pixel coords, screen center at (0, 0)
Vector2f WorldToScreenPixel(Vector2d world_point)
{
	return (world_point - camera.position) / camera.get_zoom();
}

//screen_px_point argument in pixels, screen center at (0, 0)
Vector2d ScreenPixelToWorld(Vector2f screen_px_point)
{
	return (Vector2d{screen_px_point} *camera.get_zoom()) + camera.position;
}

// from pixel coords with origin at screen center to pixel coords with origin at screen topleft corner (as used in ImGui)
Vector2f ScreenPixelToImguiCoords(Vector2f pixel)
{
	Vector2f screen_position_for_imgui;
	screen_position_for_imgui.x = pixel.x + float(screen_resolution.x) / 2.0f;
	screen_position_for_imgui.y = -pixel.y + float(screen_resolution.y) / 2.0f;
	return screen_position_for_imgui;
}

void Animation::advance()
{
	// A frame can be submitted before the first tick. Frame zero is always a valid initial pose.
	if (first_tick)
	{
		first_tick = false;
		return;
	}
	if (to_be_deleted) return;
	const auto count = static_cast<float>(texture_animated->frames.size());
	current_frame += texture_animated->animation_speed;
	if (current_frame >= count)
	{
		if (looping) current_frame = std::fmod(current_frame, count);
		else
		{
			current_frame = count - 1;
			to_be_deleted = true;
		}
	}
}

Animation::Animation(Texture_Animated* texture, bool looping_arg) :
	texture_animated(texture), looping(looping_arg)
{
	if (!texture || texture->frames.empty() || !std::isfinite(texture->animation_speed) || texture->animation_speed < 0)
		throw std::runtime_error("Invalid animation frames or speed");
}

// Subtract the origin in double precision before adding small rotated corner offsets.
array<Vector2d, 4> sprite_corners(const Matrix3x3d& transform, Vector2d origin)
{
	const auto& m = transform.matrix;
	const Vector2d center{m[0][2] - origin.x, m[1][2] - origin.y};
	const Vector2d x{m[0][0] * 0.5, m[1][0] * 0.5};
	const Vector2d y{m[0][1] * 0.5, m[1][1] * 0.5};
	return {center - x - y, center + x - y, center - x + y, center + x + y};
}

vector<Vertex>& quad_batch(Drawing_Layer& layer, Blend_Mode blend)
{
	switch (blend)
	{
	case Blend_Mode::Opaque: return layer.trianglelist_opaque;
	case Blend_Mode::Alpha: return layer.trianglelist_alpha;
	case Blend_Mode::Additive: return layer.trianglelist_additive;
	}
	throw std::runtime_error("Invalid sprite blend mode");
}

template<class SpriteType>
void enqueue_sprite(SpriteType& sprite, const Texture_Atlas_Subrect* glow)
{
	// Use the original dimensions for the pixel threshold. A long, thin beam
	// should survive the same zoom level at every orientation.
	const auto size_world = sprite.getScaling();
	if (size_world.x == 0 || size_world.y == 0 ||
		std::max(std::abs(size_world.x), std::abs(size_world.y)) < camera.get_zoom()) return;
	const auto corners = sprite_corners(sprite.getTransformation(), camera.position);
	const auto bounds = get_bounding_box(corners);
	if (!camera.relative_rectangle.intersects_rect(bounds)) return;

	int texture_id;
	Vector2f uv, size;
	if (const auto* animation = std::get_if<Animation>(&sprite.graphics))
	{
		auto texture = animation->texture_animated;
		const auto& frame = texture->frames.at(static_cast<size_t>(animation->current_frame));
		texture_id = texture->id;
		uv = frame.topleft;
		size = frame.size;
	}
	else
	{
		const auto* region = get<Texture_Atlas_Subrect*>(sprite.graphics);
		texture_id = region->texture_atlas->id;
		uv = region->topleft;
		size = region->size;
	}

	auto& batch = quad_batch(Drawing_Layers[int(sprite.drawing_layer)], sprite.blending_mode);
	for (size_t i = 0; i < corners.size(); ++i)
	{
		const float x = float(i % 2), y = float(i / 2);
		XMFLOAT2 diffuse{uv.x + x * size.x, uv.y + y * size.y};
		XMFLOAT2 glow_uv{-1.f, -1.f};
		if (glow) glow_uv = {glow->topleft.x + x * glow->size.x, glow->topleft.y + y * glow->size.y};
		batch.emplace_back(texture_id, int32_t(sprite.shader_lighting_mode),
			XMFLOAT2(float(corners[i].x), float(corners[i].y)), sprite.color, diffuse, glow_uv);
	}
}

void Sprite::Enqueue()
{
	enqueue_sprite(*this, glowmap_subrect);
}

void Sprite_Translatable_Only::Enqueue()
{
	enqueue_sprite(*this, nullptr);
}

void Linelist::Enqueue()
{
	if (vertices.empty()) return;
	if (vertices.size() % 2 || (colors.size() != 1 && colors.size() != vertices.size()))
		throw std::runtime_error("Lines require complete pairs and one color or a color per vertex");

	if (blending_mode != Blend_Mode::Additive && blending_mode != Blend_Mode::Opaque)
		throw std::runtime_error("Unsupported line blend mode");

	auto& layer = Drawing_Layers[int(drawing_layer)];
	auto& output = blending_mode == Blend_Mode::Additive ? layer.linelist_additive : layer.linelist_opaque;
	for (size_t i = 0; i < vertices.size(); i += 2)
	{
		// Clip in camera-relative doubles before narrowing to the GPU vertex format.
		const auto a = vertices[i] - camera.position;
		const auto b = vertices[i + 1] - camera.position;
		const auto visible = camera.relative_rectangle.clip_line_segment(a, b);
		if (!visible) continue;
		auto white = name_texture_atlas_subrect_map.at("white");
		auto uv = white->topleft + white->size / 2.f;
		for (double t : {visible->first, visible->second})
		{
			const Vector2d position = t == 1 ? b : Vector2d{
				std::fma(t, b.x - a.x, a.x), std::fma(t, b.y - a.y, a.y)};
			Color color = colors.front();
			if (colors.size() != 1)
			{
				const auto& from = colors[i];
				const auto& to = colors[i + 1];
				const float f = static_cast<float>(t);
				color = Color{std::lerp(from.getR(), to.getR(), f), std::lerp(from.getG(), to.getG(), f),
					std::lerp(from.getB(), to.getB(), f), std::lerp(from.getA(), to.getA(), f)};
			}
			output.emplace_back(white->texture_atlas->id, int32_t(Shader_Lighting_Mode::no_lighting),
				XMFLOAT2(position.x, position.y), color,
				XMFLOAT2(uv.x, uv.y), XMFLOAT2(-1.f, -1.f));
		}
	}
}

void Light::set_culling_threshold_distance()
{
	if (disabled || !std::isfinite(falloff_exp) || falloff_exp <= 0)
	{
		culling_threshold_distance = 0;
		disabled = true;
		return;
	}
	float intensity_r = color.getR() * intensity;
	float intensity_g = color.getG() * intensity;
	float intensity_b = color.getB() * intensity;

	float grayscale_intensity = (intensity_r + intensity_g + intensity_b) / 3.0f;
	culling_threshold_distance = pow(grayscale_intensity / minimum_light_intensity, 1.0 / falloff_exp);
}

void Light::Enqueue()
{
	if (disabled) return;
	const double camera_diagonal_half = Vector2d(camera.world_rectangle.size.x/2.0, camera.world_rectangle.size.y/2.0).get_length();

	double distance;
	if (type == Light_Type::tube)
	{
		distance = point_to_line_segment_distance(position1, position2, camera.position);
	}
	else // point, spotlight
	{
		distance = point_distance(position1, camera.position);
	}

	if (distance < (culling_threshold_distance + camera_diagonal_half) and
		camera.get_zoom() < 100000000.0)
	{
		if (number_of_active_lights < MAX_LIGHTS)
		{
			pixel_shader_constants.Lights[number_of_active_lights].position1 = XMFLOAT2(position1.x - camera.position.x, position1.y - camera.position.y);
			pixel_shader_constants.Lights[number_of_active_lights].position2 = XMFLOAT2(position2.x - camera.position.x, position2.y - camera.position.y);
			pixel_shader_constants.Lights[number_of_active_lights].direction = direction;
			pixel_shader_constants.Lights[number_of_active_lights].cone_exp = cone_exp;
			pixel_shader_constants.Lights[number_of_active_lights].color = XMFLOAT3(color.getR() * intensity, color.getG() * intensity, color.getB() * intensity);
			pixel_shader_constants.Lights[number_of_active_lights].falloff_exp = falloff_exp;
			pixel_shader_constants.Lights[number_of_active_lights].type = float(type);

			++number_of_active_lights;
		}
		else ++dropped_lights;
	}
}

void Effect::Step()
{
	sprite.translate(velocity);
	light.position1 = sprite.getPosition();

	if (sprite.graphics.index() == 1) // graphics variant contains Animation
	{
		Animation& animation = get<Animation>(sprite.graphics);
		animation.advance();
	}
}

DoubleRect Sprite::get_sprite_bounding_box(bool world_coords)
{
	const Matrix3x3d& matrix = getTransformation();

	if (world_coords == false)
	{
		return get_bounding_box(sprite_corners(matrix, camera.position)); //camera-relative sprite bounding box
	}
	else
	{
		return get_bounding_box(sprite_corners(matrix, {0, 0})); //sprite bounding box in world coords
	}
}
ComPtr<ID3DBlob> load_shader(const fs::path& path)
{
	ComPtr<ID3DBlob> blob;
	check_hresult(D3DReadFileToBlob(path.c_str(), blob.GetAddressOf()), "D3DReadFileToBlob " + path_text(path));
	return blob;
}

void InitializeDirect3d11App(D3D_DRIVER_TYPE driver, decltype(&D3D11CreateDeviceAndSwapChain) create_device)
{
	DXGI_MODE_DESC display_mode_desc = {};
	display_mode_desc.Width = screen_resolution.x;
	display_mode_desc.Height = screen_resolution.y;
	display_mode_desc.RefreshRate.Numerator = 60;
	display_mode_desc.RefreshRate.Denominator = 1;

	display_mode_desc.Format = DXGI_FORMAT_R10G10B10A2_UNORM;
	display_mode_desc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	display_mode_desc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;

	DXGI_SWAP_CHAIN_DESC swapChainDesc = {};
	swapChainDesc.BufferDesc = display_mode_desc;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.BufferCount = 1;
	swapChainDesc.OutputWindow = hwnd;
	swapChainDesc.Windowed = windowed;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	auto create = [&](UINT flags) {
		return create_device(nullptr, driver, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION,
			&swapChainDesc, SwapChain.GetAddressOf(), D3D11_Device.GetAddressOf(), nullptr,
			D3D11_Device_Context.GetAddressOf());
	};
	constexpr UINT flags = D3D11_CREATE_DEVICE_SINGLETHREADED;
#ifdef BUILD_CONFIG_DEBUG
	auto result = create(flags | D3D11_CREATE_DEVICE_DEBUG);
	// Windows Graphics Tools is an optional component on development machines.
	if (result == DXGI_ERROR_SDK_COMPONENT_MISSING) result = create(flags);
#else
	auto result = create(flags);
#endif
	check_hresult(result, "D3D11CreateDeviceAndSwapChain");

	ComPtr<IDXGIFactory> dxgi_factory;
	check_hresult(SwapChain->GetParent(IID_PPV_ARGS(dxgi_factory.GetAddressOf())), "Get swap chain factory");
	check_hresult(dxgi_factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER), "Disable Alt+Enter");

	ComPtr<ID3D11Texture2D> back_buffer;
	check_hresult(SwapChain->GetBuffer(0, IID_PPV_ARGS(back_buffer.GetAddressOf())), "SwapChain GetBuffer");
	check_hresult(D3D11_Device->CreateRenderTargetView(back_buffer.Get(), nullptr, BackBuffer_RTV.GetAddressOf()),
		"CreateRenderTargetView");

	initialize_render_pipeline();
}

void initialize_render_pipeline()
{
	D3D11_RENDER_TARGET_BLEND_DESC additive_render_target_desc = {};
	additive_render_target_desc.BlendEnable = TRUE;
	additive_render_target_desc.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	additive_render_target_desc.SrcBlend = D3D11_BLEND_ONE;
	additive_render_target_desc.DestBlend = D3D11_BLEND_ONE;
	additive_render_target_desc.BlendOp = D3D11_BLEND_OP_ADD;
	additive_render_target_desc.SrcBlendAlpha = D3D11_BLEND_ONE;
	additive_render_target_desc.DestBlendAlpha = D3D11_BLEND_ZERO;
	additive_render_target_desc.BlendOpAlpha = D3D11_BLEND_OP_ADD;

	D3D11_BLEND_DESC AdditiveBlendDesc = {};

	AdditiveBlendDesc.RenderTarget[0] = additive_render_target_desc;
	check_hresult(D3D11_Device->CreateBlendState(&AdditiveBlendDesc, Blend_Add.GetAddressOf()),
		"CreateBlendState (Blend_Add)");

	D3D11_RENDER_TARGET_BLEND_DESC alpha_render_target_desc = {};
	alpha_render_target_desc.BlendEnable = TRUE;
	alpha_render_target_desc.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	alpha_render_target_desc.SrcBlend = D3D11_BLEND_SRC_ALPHA;
	alpha_render_target_desc.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	alpha_render_target_desc.BlendOp = D3D11_BLEND_OP_ADD;
	alpha_render_target_desc.SrcBlendAlpha = D3D11_BLEND_ONE;
	alpha_render_target_desc.DestBlendAlpha = D3D11_BLEND_ZERO;
	alpha_render_target_desc.BlendOpAlpha = D3D11_BLEND_OP_ADD;

	D3D11_BLEND_DESC AlphaBlendDesc = {};

	AlphaBlendDesc.RenderTarget[0] = alpha_render_target_desc;
	check_hresult(D3D11_Device->CreateBlendState(&AlphaBlendDesc, Blend_Alpha.GetAddressOf()),
		"CreateBlendState (Blend_Alpha)");

	D3D11_VIEWPORT viewport = {};
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	viewport.Width = screen_resolution.x;
	viewport.Height = screen_resolution.y;
	viewport.MinDepth = 0.0;
	viewport.MaxDepth = 1.0;
	D3D11_Device_Context->RSSetViewports(1, &viewport);

	D3D11_SAMPLER_DESC sampler_desc = {};
	sampler_desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sampler_desc.MaxAnisotropy = 1;
	sampler_desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sampler_desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;

	check_hresult(D3D11_Device->CreateSamplerState(&sampler_desc, TextureSamplerState.GetAddressOf()),
		"CreateSamplerState (TextureSamplerState)");
	D3D11_Device_Context->PSSetSamplers(0, 1, TextureSamplerState.GetAddressOf());

	D3D11_RASTERIZER_DESC rasterizer_desc = {};
	rasterizer_desc.FillMode = D3D11_FILL_SOLID;
	rasterizer_desc.CullMode = D3D11_CULL_NONE;
	rasterizer_desc.FrontCounterClockwise = FALSE;
	rasterizer_desc.AntialiasedLineEnable = TRUE;
	rasterizer_desc.DepthClipEnable = FALSE;
	check_hresult(D3D11_Device->CreateRasterizerState(&rasterizer_desc, NonecullMode.GetAddressOf()),
		"CreateRasterizerState (NonecullMode)");

	const auto vertex_path = runtime_root() / "Shaders" / "VertexShader.cso";
	const auto pixel_path = runtime_root() / "Shaders" / "PixelShader.cso";
	auto VS_Buffer = load_shader(vertex_path);
	check_hresult(D3D11_Device->CreateVertexShader(VS_Buffer->GetBufferPointer(), VS_Buffer->GetBufferSize(),
		nullptr, D3D11_Vertex_Shader.GetAddressOf()), "CreateVertexShader " + path_text(vertex_path));
	auto PS_Buffer = load_shader(pixel_path);
	check_hresult(D3D11_Device->CreatePixelShader(PS_Buffer->GetBufferPointer(), PS_Buffer->GetBufferSize(),
		nullptr, D3D11_Pixel_Shader.GetAddressOf()), "CreatePixelShader " + path_text(pixel_path));

	D3D11_Device_Context->VSSetShader(D3D11_Vertex_Shader.Get(), 0, 0);
	D3D11_Device_Context->PSSetShader(D3D11_Pixel_Shader.Get(), 0, 0);

	D3D11_BUFFER_DESC vs_constant_buffer_desc = {};
	vs_constant_buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	vs_constant_buffer_desc.ByteWidth = sizeof(XMMATRIX); //we only pass XMMATRIX camera.projection_matrix to the VS Constant Buffer
	vs_constant_buffer_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	vs_constant_buffer_desc.CPUAccessFlags = 0;
	vs_constant_buffer_desc.MiscFlags = 0;
	check_hresult(D3D11_Device->CreateBuffer(&vs_constant_buffer_desc, nullptr, D3D11_VS_Constant_Buffer.GetAddressOf()),
		"CreateBuffer (D3D11_VS_Constant_Buffer)");

	D3D11_BUFFER_DESC ps_constant_buffer_desc = {};
	ps_constant_buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	ps_constant_buffer_desc.ByteWidth = sizeof(PS_Constant_Buffer);
	ps_constant_buffer_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	ps_constant_buffer_desc.CPUAccessFlags = 0;
	ps_constant_buffer_desc.MiscFlags = 0;
	check_hresult(D3D11_Device->CreateBuffer(&ps_constant_buffer_desc, nullptr, D3D11_PS_Constant_Buffer.GetAddressOf()),
		"CreateBuffer (D3D11_PS_Constant_Buffer)");

	const D3D11_INPUT_ELEMENT_DESC layout[] =
	{
		{"TEXID",		0, DXGI_FORMAT_R32_SINT,			0, 0,	D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"LIGHTING",	0, DXGI_FORMAT_R32_SINT,			0, 4,	D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"POSITION",	0, DXGI_FORMAT_R32G32_FLOAT,		0, 8,	D3D11_INPUT_PER_VERTEX_DATA, 0},

		{"COLOR",		0, DXGI_FORMAT_R32G32B32A32_FLOAT,	0, 16,	D3D11_INPUT_PER_VERTEX_DATA, 0},

		{"UVDIFF",		0, DXGI_FORMAT_R32G32_FLOAT,		0, 32,	D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"UVGLOW",		0, DXGI_FORMAT_R32G32_FLOAT,		0, 40,	D3D11_INPUT_PER_VERTEX_DATA, 0}
	};

	check_hresult(D3D11_Device->CreateInputLayout(layout, ARRAYSIZE(layout), VS_Buffer->GetBufferPointer(), VS_Buffer->GetBufferSize(), D3D11_Vertex_Layout.GetAddressOf()),
		"CreateInputLayout (D3D11_Vertex_Layout)");
	D3D11_Device_Context->IASetInputLayout(D3D11_Vertex_Layout.Get());

	D3D11_BUFFER_DESC vertexBufferDesc = {};
	vertexBufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	vertexBufferDesc.ByteWidth = sizeof(Vertex) * max_quads_per_batch * 4;
	vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vertexBufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	vertexBufferDesc.MiscFlags = 0;
	check_hresult(D3D11_Device->CreateBuffer(&vertexBufferDesc, nullptr, VertexBuffer.GetAddressOf()),
		"CreateBuffer (VertexBuffer)");

	// Each group of six indices addresses a quad in the current discard upload.
	vector<DWORD> temp_indices;
	temp_indices.reserve(6 * max_quads_per_batch);

	for (int i = 0; i < max_quads_per_batch; ++i)
	{
		temp_indices.emplace_back((i * 4));
		temp_indices.emplace_back((i * 4) + 1);
		temp_indices.emplace_back((i * 4) + 2);
		temp_indices.emplace_back((i * 4) + 2);
		temp_indices.emplace_back((i * 4) + 1);
		temp_indices.emplace_back((i * 4) + 3);
	}

	D3D11_SUBRESOURCE_DATA Index_Data = {};
	Index_Data.pSysMem = &temp_indices[0];

	D3D11_BUFFER_DESC indexBufferDesc = {};
	indexBufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
	indexBufferDesc.ByteWidth = sizeof(DWORD) * max_quads_per_batch * 6;
	indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	indexBufferDesc.CPUAccessFlags = 0;
	indexBufferDesc.MiscFlags = 0;
	check_hresult(D3D11_Device->CreateBuffer(&indexBufferDesc, &Index_Data, IndexBuffer.GetAddressOf()),
		"CreateBuffer (IndexBuffer)");

	// Painter order resolves visibility in this 2D pass. Depth and stencil stay disabled.
	D3D11_DEPTH_STENCIL_DESC depth_stencil_desc = {};
	depth_stencil_desc.DepthEnable = FALSE;
	depth_stencil_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth_stencil_desc.DepthFunc = D3D11_COMPARISON_LESS;
	depth_stencil_desc.StencilEnable = FALSE;
	depth_stencil_desc.StencilReadMask = D3D11_DEFAULT_STENCIL_READ_MASK;
	depth_stencil_desc.StencilWriteMask = D3D11_DEFAULT_STENCIL_WRITE_MASK;
	depth_stencil_desc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;
	depth_stencil_desc.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	depth_stencil_desc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
	depth_stencil_desc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
	depth_stencil_desc.BackFace = depth_stencil_desc.FrontFace;

	check_hresult(D3D11_Device->CreateDepthStencilState(&depth_stencil_desc, pDepthdisabledStencilState.GetAddressOf()),
		"CreateDepthStencilState (pDepthdisabledStencilState)");
	D3D11_Device_Context->OMSetDepthStencilState(pDepthdisabledStencilState.Get(), NULL);

	D3D11_Device_Context->OMSetRenderTargets(1, BackBuffer_RTV.GetAddressOf(), NULL);
	D3D11_Device_Context->RSSetState(NonecullMode.Get());
}

void Load_Texture_Atlas(const string& name, const fs::path& texture_path, const fs::path& json_path,
						std::span<const char* const> required_regions)
{
	const auto document = read_json(json_path);
	const string source = path_text(json_path);
	auto member = [&](const rapidjson::Value& object, const char* key) -> const rapidjson::Value& {
		if (!object.IsObject() || !object.HasMember(key))
			throw std::runtime_error(source + ": missing atlas field " + key);
		return object[key];
	};
	auto integer = [&](const rapidjson::Value& object, const char* key) {
		const auto& value = member(object, key);
		if (!value.IsInt()) throw std::runtime_error(source + ": expected an integer for " + key);
		return value.GetInt();
	};
	const auto& size = member(member(document, "meta"), "size");
	const int width = integer(size, "w");
	const int height = integer(size, "h");
	if (width <= 0 || height <= 0)
		throw std::runtime_error(source + ": invalid atlas size");
	const auto& frames = member(document, "frames");
	if (!frames.IsArray() || frames.Empty())
		throw std::runtime_error(source + ": expected a nonempty frames array");

	// Validate the full atlas before publishing any pointers to sprites.
	struct Region { string name; Vector2f origin, size; };
	vector<Region> regions;
	unordered_set<string> names;
	for (const auto& entry : frames.GetArray())
	{
		const auto& filename = member(entry, "filename");
		if (!filename.IsString() || !filename.GetStringLength())
			throw std::runtime_error(source + ": invalid frame filename");
		string key(filename.GetString(), filename.GetStringLength());
		if (!names.insert(key).second || name_texture_atlas_subrect_map.contains(key))
			throw std::runtime_error(source + ": duplicate atlas region " + key);
		if (entry.HasMember("rotated") && (!entry["rotated"].IsBool() || entry["rotated"].GetBool()))
			throw std::runtime_error(source + ": unsupported rotation for " + key);
		const auto& frame = member(entry, "frame");
		const int x = integer(frame, "x"), y = integer(frame, "y");
		const int w = integer(frame, "w"), h = integer(frame, "h");
		if (x < 0 || y < 0 || w <= 0 || h <= 0 || x > width - w || y > height - h)
			throw std::runtime_error(source + ": frame outside atlas for " + key);
		regions.push_back({key, {float(x) / width, float(y) / height}, {float(w) / width, float(h) / height}});
	}
	for (const char* key : required_regions)
		if (!names.contains(key)) throw std::runtime_error(source + ": missing atlas region " + key);

	auto& atlas = Texture_Atlases.emplace_back(next_texture_slot(), name, texture_path, Vector2i{width, height});
	for (const auto& region : regions)
	{
		auto& subrect = Texture_Atlas_Subrects.emplace_back(&atlas, region.origin, region.size);
		name_texture_atlas_subrect_map.emplace(region.name, &subrect);
	}
}

void Load_Texture_Animated(const string& name, const fs::path& texture_path, Vector2i dimensions,
						   int last_frame, float speed, Vector2i frame_size, bool looping)
{
	if (name_animation_map.contains(name))
		throw std::runtime_error(path_text(texture_path) + ": duplicate animation " + name);
	auto& texture = Animated_Textures.emplace_back(next_texture_slot(), name, texture_path,
		dimensions, last_frame, speed, frame_size);
	auto& animation = Animations.emplace_back(&texture, looping);
	name_animation_map.emplace(name, &animation);
}

void LoadResources()
{
	const auto textures = runtime_root() / "Textures";
	Load_Texture_Atlas("texture_atlas_1", textures / "texture_atlas_1.png",
		textures / "texture_atlas_1.json", required_atlas_regions);
	Load_Texture_Animated("exp_1", textures / "exp_1.png", {4096, 3072}, 47, 1.f, {512, 512}, false);
	Load_Texture_Animated("missile_trail_1", textures / "missile_trail_1.png", {1792, 1792}, 48, 1.f, {256, 256}, false);
	Load_Texture_Animated("warpmap", textures / "warpmap.png", {8192, 4096}, 29, 1.f, {1024, 1024}, true);
	Load_Texture_Animated("muzzle_flash", textures / "muzzle_flash.png", {1280, 256}, 4, 1.f, {256, 256}, false);
	Load_Texture_Animated("redbeamglow", textures / "redbeamglow.png", {4096, 1536}, 23, 1.f, {512, 512}, true);
	bind_textures();
}

void Render()
{
	// CPU vertices are already camera-relative. The shader needs only the projection.
	D3D11_Device_Context->UpdateSubresource(D3D11_VS_Constant_Buffer.Get(), 0, nullptr, &camera.projection_matrix, 0, 0);
	D3D11_Device_Context->VSSetConstantBuffers(0, 1, D3D11_VS_Constant_Buffer.GetAddressOf());

	D3D11_Device_Context->UpdateSubresource(D3D11_PS_Constant_Buffer.Get(), 0, nullptr, &pixel_shader_constants, 0, 0);
	D3D11_Device_Context->PSSetConstantBuffers(0, 1, D3D11_PS_Constant_Buffer.GetAddressOf());

	number_of_active_lights = 0;
	dropped_lights = 0;

	for (Drawing_Layer& layer : Drawing_Layers)
	{
		layer.Draw();
	}

	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

	if (frame_pacing.mode == Frame_Mode::Limited)
	{
		nanoseconds frame_time = Stopwatch_FPS_limit.get_elapsed_time();
		nanoseconds remaining_time = frame_pacing.interval - frame_time;

		if (remaining_time > nanoseconds(1000000)) // 1 ms
		{
			std::this_thread::sleep_for(remaining_time*0.9);
		}

		do
		{
			frame_time = Stopwatch_FPS_limit.get_elapsed_time();
		}
		while
			(frame_time < frame_pacing.interval);
	}

	if (past_frametimes.size() == 60) past_frametimes.pop_front();
	past_frametimes.push_back(Stopwatch_FPS_limit.restart());

	if (Second.get_elapsed_time().count() > nanoseconds_per_second / 2)
	{
		Second.restart();
		nanoseconds total_frame_time = std::accumulate(past_frametimes.begin(), past_frametimes.end(), nanoseconds(0));
		average_frame_time = total_frame_time / past_frametimes.size();
		average_fps = nanoseconds_per_second / average_frame_time.count();
	}

	const UINT Sync_interval = frame_pacing.mode == Frame_Mode::VSync ? 1u : 0u;
	const HRESULT presented = SwapChain->Present(Sync_interval, 0);
	if (presented == DXGI_ERROR_DEVICE_REMOVED || presented == DXGI_ERROR_DEVICE_RESET)
		check_hresult(D3D11_Device->GetDeviceRemovedReason(), "Present (device lost)");
	check_hresult(presented, "Present");
}
