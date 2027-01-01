#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <cstddef>
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "ShaderInterface.hlsli"

inline constexpr int MAX_LIGHTS = JNC_MAX_LIGHTS;
inline constexpr int TEXTURE_SLOTS = JNC_TEXTURE_SLOTS;
// Larger queues are split at primitive boundaries by draw_vertex_batches.
inline constexpr int max_quads_per_batch = 4096;
inline constexpr double meters_per_au = 149'597'870'700.0;
inline constexpr double nanoseconds_per_second = 1'000'000'000.0;

//std
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <array>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <thread>
#include <optional>
#include <cmath>
#include <stdexcept>
#include <span>
#include <string_view>
#include <limits>
#include <cstring>
#include <variant>

//directx
#include <d3d11.h>
#include <wrl/client.h>
#include <dxgi.h>
#include <dinput.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <tchar.h>

#include <WICTextureLoader.h>
#include "RuntimeFiles.h"

// Rect
#include "Utilities.h"
#include "Vector2.h"
#include "Matrix.h"
#include "Rect.h"

// imgui
#include "imgui-master\imgui.h"
#include "imgui-master\imgui_impl_win32.h"
#include "imgui-master\imgui_impl_dx11.h"

using std::vector;
using std::array;
using std::string;
using std::wstring;
using std::min;
using std::to_string;
using std::ifstream;
using std::unordered_map;
using std::max;
using std::remove_if;
using std::unordered_set;
using std::get;
using std::optional;
using std::clamp;
using std::variant;
using std::holds_alternative;

using DirectX::XMFLOAT4;
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT2;
using DirectX::XMMATRIX;
using DirectX::CreateWICTextureFromFile;

extern int number_of_active_lights;
extern int dropped_lights;

using Microsoft::WRL::ComPtr;

extern ComPtr<ID3D11Device> D3D11_Device;
extern ComPtr<ID3D11DeviceContext> D3D11_Device_Context;
extern ComPtr<IDXGISwapChain> SwapChain;
extern ComPtr<ID3D11RenderTargetView> BackBuffer_RTV;
extern ComPtr<ID3D11DepthStencilState> pDepthdisabledStencilState;
extern ComPtr<ID3D11InputLayout> D3D11_Vertex_Layout;
extern ComPtr<ID3D11VertexShader> D3D11_Vertex_Shader;
extern ComPtr<ID3D11PixelShader> D3D11_Pixel_Shader;
extern ComPtr<ID3D11Buffer> D3D11_PS_Constant_Buffer;
extern ComPtr<ID3D11Buffer> D3D11_VS_Constant_Buffer;
extern ComPtr<ID3D11BlendState> Blend_Add;
extern ComPtr<ID3D11BlendState> Blend_Alpha;
extern ComPtr<ID3D11RasterizerState> NonecullMode;
extern ComPtr<ID3D11SamplerState> TextureSamplerState;
extern ComPtr<ID3D11Buffer> VertexBuffer;
extern ComPtr<ID3D11Buffer> IndexBuffer;
extern ComPtr<IDirectInput8> DirectInput;

void check_hresult(HRESULT result, std::string_view operation);
void check_win32(BOOL success, const char* operation);

enum class Blend_Mode
{
	Opaque, Alpha, Additive
};

enum class Topology_Type
{
	Trianglelist, Linelist
};

enum class Shader_Lighting_Mode
{
	normal_lighting, no_lighting
};

enum class Active_Sprite //used in Drawable component
{
	Normal, Icon, None
};

enum class Order_Status
{
	Pending, In_Progress, Finished, Failed
};

enum class Draw_Layer
{
	Background_and_Universe = 0,
	Effects_Lower = 1,
	Spacecrafts = 2,
	Effects_Higher = 3,
	GUI_Lower = 4,
	GUI_Higher = 5
};

// *** Classes declarations *** //

class Vertex;
class GpuLight;
class VS_Constant_Buffer;
class PS_Constant_Buffer;
class Camera;
class Mouse;
class Linelist;
class Sprite;
class Icon;
class Particle;
class Color;
class EntityHandle;

class Texture_Atlas;
class Texture_Animated;

class Texture_Atlas_Subrect;
class Animation;

extern unordered_map<string, Texture_Atlas_Subrect*> name_texture_atlas_subrect_map;
extern unordered_map<string, Animation*> name_animation_map;

void InitializeWindow(HINSTANCE instance, int show);
void InitDirectInput(HINSTANCE instance);
void InitializeDirect3d11App(D3D_DRIVER_TYPE driver,
							decltype(&D3D11CreateDeviceAndSwapChain) create_device = D3D11CreateDeviceAndSwapChain);
void initialize_render_pipeline();
void Initialize_game();
void Draw_Frame();
void Render();
void CleanUp();
LRESULT CALLBACK WndProc(const HWND hWnd, const UINT msg, const WPARAM wParam, const LPARAM lParam);
Vector2d WorldToSpriteCoords(const Vector2d& point, Sprite& sprite);
Vector2d SpriteToWorldCoords(const Vector2d& point, Sprite& sprite);
Vector2f WorldToScreenCoords(Vector2d point);
Vector2d ScreenToWorldCoords(Vector2f point);
vector<Vector2d> GetCircleVertices(Vector2d position_arg, double radius_arg, int resolution_arg);
void spawn_systems();
void spawn_celestial_bodies();
void DrawGUI();

extern Stopwatch Stopwatch_FPS_limit;
extern Stopwatch Second;

inline constexpr LPCTSTR WndClassName = L"DirectX Game";
extern HWND hwnd;
extern HINSTANCE window_class_instance;
extern bool imgui_win32_ready;
extern bool imgui_dx11_ready;
extern bool window_focused;
extern bool clock_interrupted;

extern Vector2i screen_resolution;
extern bool windowed;
extern bool running;
extern bool paused;
extern bool debug;
extern bool show_demo_window;
extern double camera_scrolling_speed;
extern double camera_smoothing_factor; //bigger = more camera inertia
extern const vector<Vector2d> collision_square;

extern float average_fps;
enum class Frame_Mode { Uncapped, Limited, VSync };
struct Frame_Pacing
{
	Frame_Mode mode = Frame_Mode::Uncapped;
	nanoseconds interval{};
};
extern Frame_Pacing frame_pacing;
extern nanoseconds average_frame_time;
extern std::deque<nanoseconds> past_frametimes;

extern int num_of_systems;
extern Vector2d galaxy_size; //determined dynamically based on num_of_systems
inline constexpr double system_radius{meters_per_au};
inline constexpr double jump_node_radius{1500.0};
inline constexpr double icon_culling_view_size{meters_per_au * 8};

inline constexpr double minimum_light_intensity = 0.05; // lights weaker than this get culled if outside the camera rectangle

extern vector<string> greek_letter_names; //The public stars.json key remains "magnitudes".
extern vector<string> constellations;

// Float channels must be in [0, 1]. Integer channels saturate at 255 before conversion.
class Color
{
public:
	Color() : r(1.0f), g(0.0f), b(0.0f), a(1.0f)
	{}

	Color(float red, float green, float blue, float alpha = 1.0f)
		: r(red), g(green), b(blue), a(alpha)
	{
		validate();
	}

	Color(unsigned int red, unsigned int green, unsigned int blue, unsigned int alpha = 255)
	{
		r = clamp(red, 0u, 255u) / 255.0f;
		g = clamp(green, 0u, 255u) / 255.0f;
		b = clamp(blue, 0u, 255u) / 255.0f;
		a = clamp(alpha, 0u, 255u) / 255.0f;
	}

	inline float getR() const { return r; }
	inline float getG() const { return g; }
	inline float getB() const { return b; }
	inline float getA() const { return a; }

	inline XMFLOAT4 getXMFLOAT4()
	{
		return XMFLOAT4(r, g, b, a);
	}

	inline XMFLOAT3 getXMFLOAT3()
	{
		return XMFLOAT3(r, g, b);
	}

	inline void setR(float red) { r = clamp(red, 0.0f, 1.0f); }
	inline void setG(float green) { g = clamp(green, 0.0f, 1.0f); }
	inline void setB(float blue) { b = clamp(blue, 0.0f, 1.0f); }
	inline void setA(float alpha) { a = clamp(alpha, 0.0f, 1.0f); }

	inline void print_rgba() const
	{
		std::cout << format("R:{}, G:{}, B:{}, A:{}\n", r, g, b, a);
	}

private:
	float r;
	float g;
	float b;
	float a;

	inline void validate() const
	{
		if (r < 0.0f or r > 1.0f or g < 0.0f or g > 1.0f or b < 0.0f or b > 1.0f or a < 0.0f or a > 1.0f)
		{
			throw std::out_of_range("Color values must be between 0.0 and 1.0.");
		}
	}
};

namespace Colors
{
	inline const Color AliceBlue = {0.941176534f, 0.972549081f, 1.000000000f};
	inline const Color AntiqueWhite = {0.980392218f, 0.921568692f, 0.843137324f};
	inline const Color Aqua = {0.000000000f, 1.000000000f, 1.000000000f};
	inline const Color Aquamarine = {0.498039246f, 1.000000000f, 0.831372619f};
	inline const Color Azure = {0.941176534f, 1.000000000f, 1.000000000f};
	inline const Color Beige = {0.960784376f, 0.960784376f, 0.862745166f};
	inline const Color Bisque = {1.000000000f, 0.894117713f, 0.768627524f};
	inline const Color Black = {0.000000000f, 0.000000000f, 0.000000000f};
	inline const Color BlanchedAlmond = {1.000000000f, 0.921568692f, 0.803921640f};
	inline const Color Blue = {0.000000000f, 0.000000000f, 1.000000000f};
	inline const Color BlueViolet = {0.541176498f, 0.168627456f, 0.886274576f};
	inline const Color Brown = {0.647058845f, 0.164705887f, 0.164705887f};
	inline const Color BurlyWood = {0.870588303f, 0.721568644f, 0.529411793f};
	inline const Color CadetBlue = {0.372549027f, 0.619607866f, 0.627451003f};
	inline const Color Chartreuse = {0.498039246f, 1.000000000f, 0.000000000f};
	inline const Color Chocolate = {0.823529482f, 0.411764741f, 0.117647067f};
	inline const Color Coral = {1.000000000f, 0.498039246f, 0.313725501f};
	inline const Color CornflowerBlue = {0.392156899f, 0.584313750f, 0.929411829f};
	inline const Color Cornsilk = {1.000000000f, 0.972549081f, 0.862745166f};
	inline const Color Crimson = {0.862745166f, 0.078431375f, 0.235294133f};
	inline const Color Cyan = {0.000000000f, 1.000000000f, 1.000000000f};
	inline const Color DarkBlue = {0.000000000f, 0.000000000f, 0.545098066f};
	inline const Color DarkCyan = {0.000000000f, 0.545098066f, 0.545098066f};
	inline const Color DarkGoldenrod = {0.721568644f, 0.525490224f, 0.043137256f};
	inline const Color DarkGray = {0.662745118f, 0.662745118f, 0.662745118f};
	inline const Color DarkGreen = {0.000000000f, 0.392156899f, 0.000000000f};
	inline const Color DarkKhaki = {0.741176486f, 0.717647076f, 0.419607878f};
	inline const Color DarkMagenta = {0.545098066f, 0.000000000f, 0.545098066f};
	inline const Color DarkOliveGreen = {0.333333343f, 0.419607878f, 0.184313729f};
	inline const Color DarkOrange = {1.000000000f, 0.549019635f, 0.000000000f};
	inline const Color DarkOrchid = {0.600000024f, 0.196078449f, 0.800000072f};
	inline const Color DarkRed = {0.545098066f, 0.000000000f, 0.000000000f};
	inline const Color DarkSalmon = {0.913725555f, 0.588235319f, 0.478431404f};
	inline const Color DarkSeaGreen = {0.560784340f, 0.737254918f, 0.545098066f};
	inline const Color DarkSlateBlue = {0.282352954f, 0.239215702f, 0.545098066f};
	inline const Color DarkSlateGray = {0.184313729f, 0.309803933f, 0.309803933f};
	inline const Color DarkTurquoise = {0.000000000f, 0.807843208f, 0.819607913f};
	inline const Color DarkViolet = {0.580392182f, 0.000000000f, 0.827451050f};
	inline const Color DeepPink = {1.000000000f, 0.078431375f, 0.576470613f};
	inline const Color DeepSkyBlue = {0.000000000f, 0.749019623f, 1.000000000f};
	inline const Color DimGray = {0.411764741f, 0.411764741f, 0.411764741f};
	inline const Color DodgerBlue = {0.117647067f, 0.564705908f, 1.000000000f};
	inline const Color Firebrick = {0.698039234f, 0.133333340f, 0.133333340f};
	inline const Color FloralWhite = {1.000000000f, 0.980392218f, 0.941176534f};
	inline const Color ForestGreen = {0.133333340f, 0.545098066f, 0.133333340f};
	inline const Color Fuchsia = {1.000000000f, 0.000000000f, 1.000000000f};
	inline const Color Gainsboro = {0.862745166f, 0.862745166f, 0.862745166f};
	inline const Color GhostWhite = {0.972549081f, 0.972549081f, 1.000000000f};
	inline const Color Gold = {1.000000000f, 0.843137324f, 0.000000000f};
	inline const Color Goldenrod = {0.854902029f, 0.647058845f, 0.125490203f};
	inline const Color Gray = {0.501960814f, 0.501960814f, 0.501960814f};
	inline const Color Green = {0.000000000f, 0.501960814f, 0.000000000f};
	inline const Color GreenYellow = {0.678431392f, 1.000000000f, 0.184313729f};
	inline const Color Honeydew = {0.941176534f, 1.000000000f, 0.941176534f};
	inline const Color HotPink = {1.000000000f, 0.411764741f, 0.705882370f};
	inline const Color IndianRed = {0.803921640f, 0.360784322f, 0.360784322f};
	inline const Color Indigo = {0.294117659f, 0.000000000f, 0.509803951f};
	inline const Color Ivory = {1.000000000f, 1.000000000f, 0.941176534f};
	inline const Color Khaki = {0.941176534f, 0.901960850f, 0.549019635f};
	inline const Color Lavender = {0.901960850f, 0.901960850f, 0.980392218f};
	inline const Color LavenderBlush = {1.000000000f, 0.941176534f, 0.960784376f};
	inline const Color LawnGreen = {0.486274540f, 0.988235354f, 0.000000000f};
	inline const Color LemonChiffon = {1.000000000f, 0.980392218f, 0.803921640f};
	inline const Color LightBlue = {0.678431392f, 0.847058892f, 0.901960850f};
	inline const Color LightCoral = {0.941176534f, 0.501960814f, 0.501960814f};
	inline const Color LightCyan = {0.878431439f, 1.000000000f, 1.000000000f};
	inline const Color LightGoldenrodYellow = {0.980392218f, 0.980392218f, 0.823529482f};
	inline const Color LightGreen = {0.564705908f, 0.933333397f, 0.564705908f};
	inline const Color LightGray = {0.827451050f, 0.827451050f, 0.827451050f};
	inline const Color LightPink = {1.000000000f, 0.713725507f, 0.756862819f};
	inline const Color LightSalmon = {1.000000000f, 0.627451003f, 0.478431404f};
	inline const Color LightSeaGreen = {0.125490203f, 0.698039234f, 0.666666687f};
	inline const Color LightSkyBlue = {0.529411793f, 0.807843208f, 0.980392218f};
	inline const Color LightSlateGray = {0.466666698f, 0.533333361f, 0.600000024f};
	inline const Color LightSteelBlue = {0.690196097f, 0.768627524f, 0.870588303f};
	inline const Color LightYellow = {1.000000000f, 1.000000000f, 0.878431439f};
	inline const Color Lime = {0.000000000f, 1.000000000f, 0.000000000f};
	inline const Color LimeGreen = {0.196078449f, 0.803921640f, 0.196078449f};
	inline const Color Linen = {0.980392218f, 0.941176534f, 0.901960850f};
	inline const Color Magenta = {1.000000000f, 0.000000000f, 1.000000000f};
	inline const Color Maroon = {0.501960814f, 0.000000000f, 0.000000000f};
	inline const Color MediumAquamarine = {0.400000036f, 0.803921640f, 0.666666687f};
	inline const Color MediumBlue = {0.000000000f, 0.000000000f, 0.803921640f};
	inline const Color MediumOrchid = {0.729411781f, 0.333333343f, 0.827451050f};
	inline const Color MediumPurple = {0.576470613f, 0.439215720f, 0.858823597f};
	inline const Color MediumSeaGreen = {0.235294133f, 0.701960802f, 0.443137288f};
	inline const Color MediumSlateBlue = {0.482352972f, 0.407843173f, 0.933333397f};
	inline const Color MediumSpringGreen = {0.000000000f, 0.980392218f, 0.603921592f};
	inline const Color MediumTurquoise = {0.282352954f, 0.819607913f, 0.800000072f};
	inline const Color MediumVioletRed = {0.780392230f, 0.082352944f, 0.521568656f};
	inline const Color MidnightBlue = {0.098039225f, 0.098039225f, 0.439215720f};
	inline const Color MintCream = {0.960784376f, 1.000000000f, 0.980392218f};
	inline const Color MistyRose = {1.000000000f, 0.894117713f, 0.882353008f};
	inline const Color Moccasin = {1.000000000f, 0.894117713f, 0.709803939f};
	inline const Color NavajoWhite = {1.000000000f, 0.870588303f, 0.678431392f};
	inline const Color Navy = {0.000000000f, 0.000000000f, 0.501960814f};
	inline const Color OldLace = {0.992156923f, 0.960784376f, 0.901960850f};
	inline const Color Olive = {0.501960814f, 0.501960814f, 0.000000000f};
	inline const Color OliveDrab = {0.419607878f, 0.556862772f, 0.137254909f};
	inline const Color Orange = {1.000000000f, 0.647058845f, 0.000000000f};
	inline const Color OrangeRed = {1.000000000f, 0.270588249f, 0.000000000f};
	inline const Color Orchid = {0.854902029f, 0.439215720f, 0.839215755f};
	inline const Color PaleGoldenrod = {0.933333397f, 0.909803987f, 0.666666687f};
	inline const Color PaleGreen = {0.596078455f, 0.984313786f, 0.596078455f};
	inline const Color PaleTurquoise = {0.686274529f, 0.933333397f, 0.933333397f};
	inline const Color PaleVioletRed = {0.858823597f, 0.439215720f, 0.576470613f};
	inline const Color PapayaWhip = {1.000000000f, 0.937254965f, 0.835294187f};
	inline const Color PeachPuff = {1.000000000f, 0.854902029f, 0.725490212f};
	inline const Color Peru = {0.803921640f, 0.521568656f, 0.247058839f};
	inline const Color Pink = {1.000000000f, 0.752941251f, 0.796078503f};
	inline const Color Plum = {0.866666734f, 0.627451003f, 0.866666734f};
	inline const Color PowderBlue = {0.690196097f, 0.878431439f, 0.901960850f};
	inline const Color Purple = {0.501960814f, 0.000000000f, 0.501960814f};
	inline const Color Red = {1.000000000f, 0.000000000f, 0.000000000f};
	inline const Color RosyBrown = {0.737254918f, 0.560784340f, 0.560784340f};
	inline const Color RoyalBlue = {0.254901975f, 0.411764741f, 0.882353008f};
	inline const Color SaddleBrown = {0.545098066f, 0.270588249f, 0.074509807f};
	inline const Color Salmon = {0.980392218f, 0.501960814f, 0.447058856f};
	inline const Color SandyBrown = {0.956862807f, 0.643137276f, 0.376470625f};
	inline const Color SeaGreen = {0.180392161f, 0.545098066f, 0.341176480f};
	inline const Color SeaShell = {1.000000000f, 0.960784376f, 0.933333397f};
	inline const Color Sienna = {0.627451003f, 0.321568638f, 0.176470593f};
	inline const Color Silver = {0.752941251f, 0.752941251f, 0.752941251f};
	inline const Color SkyBlue = {0.529411793f, 0.807843208f, 0.921568692f};
	inline const Color SlateBlue = {0.415686309f, 0.352941185f, 0.803921640f};
	inline const Color SlateGray = {0.439215720f, 0.501960814f, 0.564705908f};
	inline const Color Snow = {1.000000000f, 0.980392218f, 0.980392218f};
	inline const Color SpringGreen = {0.000000000f, 1.000000000f, 0.498039246f};
	inline const Color SteelBlue = {0.274509817f, 0.509803951f, 0.705882370f};
	inline const Color Tan = {0.823529482f, 0.705882370f, 0.549019635f};
	inline const Color Teal = {0.000000000f, 0.501960814f, 0.501960814f};
	inline const Color Thistle = {0.847058892f, 0.749019623f, 0.847058892f};
	inline const Color Tomato = {1.000000000f, 0.388235331f, 0.278431386f};
	inline const Color Turquoise = {0.250980407f, 0.878431439f, 0.815686345f};
	inline const Color Violet = {0.933333397f, 0.509803951f, 0.933333397f};
	inline const Color Wheat = {0.960784376f, 0.870588303f, 0.701960802f};
	inline const Color White = {1.000000000f, 1.000000000f, 1.000000000f};
	inline const Color WhiteSmoke = {0.960784376f, 0.960784376f, 0.960784376f};
	inline const Color Yellow = {1.000000000f, 1.000000000f, 0.000000000f};
	inline const Color YellowGreen = {0.603921592f, 0.803921640f, 0.196078449f};
};

inline const Color system_circle_color{1.0f, 1.0f, 1.0f, 1.0f};

class Texture_Atlas_Subrect
{
public:
	Texture_Atlas* texture_atlas;
	Vector2f topleft; // topleft and size are RELATIVE coordinates, from 0.0f to 1.0f!
	Vector2f size;

	Texture_Atlas_Subrect(Texture_Atlas* atlas, Vector2f topleft_arg, Vector2f size_arg) :
		texture_atlas(atlas),
		topleft(topleft_arg),
		size(size_arg)
	{}
};

class Animation
{
public:
	Texture_Animated* texture_animated;
	float current_frame = 0.0f;
	bool first_tick = true;
	bool looping;
	bool to_be_deleted = false;

	Animation(Texture_Animated* texture, bool looping_arg);

	void advance();
};

class Transformable
{
public:
	Transformable(Vector2d position_arg, double orientation_arg, Vector2d scaling_arg) :
		position(position_arg),
		rotation(orientation_arg),
		scaling(scaling_arg),
		Transformation(GetTranslationMatrix(position_arg) * rotation_2d_rad(orientation_arg) * GetScalingMatrix(scaling_arg))
	{
		// A collapsed sprite can still be culled or drawn. Only picking needs an inverse.
	}

	Transformable()
	{}

	inline const Vector2d& getPosition() const
	{
		return position;
	}

	inline double getRotation() const
	{
		return rotation;
	}

	inline const Vector2d& getScaling() const
	{
		return scaling;
	}

	inline void setPosition(Vector2d pos)
	{
		position = pos;

		TransformationNeedsUpdate = true;
		InverseTransformationNeedsUpdate = true;
	}

	inline void setRotation(double rad)
	{
		rotation = normalize_angle_rad(rad);

		TransformationNeedsUpdate = true;
		InverseTransformationNeedsUpdate = true;
	}

	inline void setScaling(Vector2d scale)
	{
		scaling = scale;

		TransformationNeedsUpdate = true;
		InverseTransformationNeedsUpdate = true;
	}

	const Matrix3x3d& getTransformation()
	{
		if (TransformationNeedsUpdate)
		{
			//recompute Transformation
			Transformation = GetTranslationMatrix(position) * rotation_2d_rad(rotation) * GetScalingMatrix(scaling);
			TransformationNeedsUpdate = false;
		}

		return Transformation;
	}

	const Matrix3x3d& getInverseTransformation()
	{
		if (InverseTransformationNeedsUpdate)
		{
			//recompute InverseTransformation
			InverseTransformation = GetInverse(getTransformation());
			InverseTransformationNeedsUpdate = false;
		}

		return InverseTransformation;
	}

private:
	Vector2d position; //global world position
	double rotation;
	Vector2d scaling;

	Matrix3x3d Transformation; //translation, rotation, scaling
	bool TransformationNeedsUpdate = false;
	Matrix3x3d InverseTransformation;
	bool InverseTransformationNeedsUpdate = true;
};

// optimized for purely translatable sprites, rotation and scaling is set at construction and fixed, no inverse transformation, direct matrix editing for translation
class Translatable
{
public:
	Translatable(Vector2d position_arg, double orientation_arg, Vector2d scaling_arg) :
		position(position_arg),
		rotation(orientation_arg),
		scaling(scaling_arg),
		CombinedRotationScaling(rotation_2d_rad(orientation_arg) * GetScalingMatrix(scaling_arg))
	{
		Transformation = GetTranslationMatrix(position_arg) * CombinedRotationScaling;
	}

	Translatable()
	{}

	inline const Vector2d& getPosition() const
	{
		return position;
	}

	inline double getRotation() const
	{
		return rotation;
	}

	inline const Vector2d& getScaling() const
	{
		return scaling;
	}

	inline void setPosition(Vector2d pos)
	{
		position = pos;
		Transformation.matrix[0][2] = pos.x;
		Transformation.matrix[1][2] = pos.y;
	}

	inline void translate(Vector2d velocity)
	{
		position += velocity;
		Transformation.matrix[0][2] += velocity.x;
		Transformation.matrix[1][2] += velocity.y;
	}

	const Matrix3x3d& getTransformation()
	{
		return Transformation;
	}

private:
	Vector2d position; //global world position
	double rotation;
	Vector2d scaling;

	Matrix3x3d Transformation; //translation, rotation, scaling
	Matrix3x3d CombinedRotationScaling;
};

class Sprite_Translatable_Only : public Translatable
{
public:
	Color color;
	Draw_Layer drawing_layer;
	variant<Texture_Atlas_Subrect*, Animation> graphics;
	Blend_Mode blending_mode;
	Shader_Lighting_Mode shader_lighting_mode;	// 0: normal lighting, 1: no lighting

	Sprite_Translatable_Only(Shader_Lighting_Mode shader_lighting_mode_arg, Color color_arg, Draw_Layer drawing_layer_arg, variant<Texture_Atlas_Subrect*, Animation> graphics_arg, Blend_Mode blending_mode_arg,
		   Vector2d position_arg, double orientation_arg, Vector2d scaling_arg) :
		Translatable(position_arg, orientation_arg, scaling_arg),
		shader_lighting_mode(shader_lighting_mode_arg),
		color(color_arg),
		drawing_layer(drawing_layer_arg),
		graphics(graphics_arg),
		blending_mode(blending_mode_arg)
	{}

	Sprite_Translatable_Only()
	{}

	void Enqueue();
};

class Camera final
{
private:
	double zoom = 1.0;

public:
	Vector2d position;

	Vector2d target_position;
	double target_world_units_per_pixel = 1.0;

	// Projection matrix, initialized as identity matrix
	XMMATRIX projection_matrix = DirectX::XMMatrixIdentity();

	DoubleRect relative_rectangle;
	DoubleRect world_rectangle;
	Vector2d view_size_world;

	static constexpr double minimum_zoom = 0.001;
	static constexpr double maximum_zoom = 1e12;

	static double bounded_zoom(double value)
	{
		return std::isnan(value) ? 1.0 : clamp(value, minimum_zoom, maximum_zoom);
	}

	Camera()
	{}

	void refresh()
	{
		view_size_world = Vector2d(screen_resolution.x * zoom, screen_resolution.y * zoom);

		Vector2d cam_scale_half = view_size_world / 2.0;
		Vector2d cam_topleft = cam_scale_half.get_negated();

		relative_rectangle = DoubleRect{cam_topleft, view_size_world};
		world_rectangle = DoubleRect{cam_topleft + position, view_size_world};
	}

	inline double get_zoom() const
	{
		return zoom;
	}

	void set_zoom(double new_zoom)
	{
		zoom = bounded_zoom(new_zoom);
		refresh();
		update_projection_matrix();
	}

	void Step();

	void update_projection_matrix()
	{
		projection_matrix = DirectX::XMMatrixOrthographicLH(float(screen_resolution.x) * float(zoom), float(screen_resolution.y) * float(zoom), 0.0f, 1.0f);
	}
};
extern Camera camera;

class Sprite : public Transformable
{
public:
	Color color;
	Draw_Layer drawing_layer;
	variant<Texture_Atlas_Subrect*, Animation> graphics;
	Texture_Atlas_Subrect* glowmap_subrect;
	Blend_Mode blending_mode;
	Shader_Lighting_Mode shader_lighting_mode;	// 0 = normal lighting, 1 = no lighting

	Sprite(Shader_Lighting_Mode shader_lighting_mode_arg, Color color_arg, Draw_Layer drawing_layer_arg, variant<Texture_Atlas_Subrect*, Animation> graphics_arg, Blend_Mode blending_mode_arg,
		   Vector2d position_arg, double orientation_arg, Vector2d scaling_arg, Texture_Atlas_Subrect* glowmap_subrect_arg = nullptr) :
		Transformable(position_arg, orientation_arg, scaling_arg),
		shader_lighting_mode(shader_lighting_mode_arg),
		color(color_arg),
		drawing_layer(drawing_layer_arg),
		graphics(graphics_arg),
		glowmap_subrect(glowmap_subrect_arg),
		blending_mode(blending_mode_arg)
	{}

	Sprite()
	{}

	DoubleRect get_sprite_bounding_box(bool world_coords);

	void Enqueue();
};

extern Sprite background_sprite;

class Icon
{
public:
	Sprite sprite;
	Vector2d size_on_screen{double(screen_resolution.x) * 0.0125,
							double(screen_resolution.x) * 0.0125}; //size of the icon in pixels

	Icon(Color color_arg,
		 Draw_Layer drawing_layer_arg,
		 Blend_Mode blending_mode_arg,
		 Texture_Atlas_Subrect* texture_subrect_arg,
		 Vector2d size_on_screen_arg) :
		sprite(Shader_Lighting_Mode::no_lighting, color_arg, drawing_layer_arg, texture_subrect_arg, blending_mode_arg,
			   Vector2d{0.0,0.0}, 0, size_on_screen_arg * camera.get_zoom()),
		size_on_screen(size_on_screen_arg)
	{}
};

// Adjacent segments share an endpoint in a strip, but need separate vertices in a line list.
template<class T>
vector<T> linestrip_to_linelist(const vector<T>& strip)
{
	if (strip.size() < 2) return {};
	vector<T> pairs;
	pairs.reserve((strip.size() - 1) * 2);
	for (size_t i = 1; i < strip.size(); ++i)
	{
		pairs.push_back(strip[i - 1]);
		pairs.push_back(strip[i]);
	}
	return pairs;
}

class Linelist final
{
public:
	Draw_Layer drawing_layer;
	vector<Vector2d> vertices;
	Blend_Mode blending_mode;
	vector<Color> colors; // contains either a single color for all vertices, or multiple colors - one for each vertex

	Linelist(Color color_arg, Draw_Layer drawing_layer_arg, Blend_Mode blending_mode_arg) :
		drawing_layer(drawing_layer_arg), blending_mode(blending_mode_arg)
	{
		colors.emplace_back(color_arg);
	}

	Linelist(Color color_arg, Draw_Layer drawing_layer_arg, Blend_Mode blending_mode_arg, vector<Vector2d> vertices_arg) :
		drawing_layer(drawing_layer_arg), blending_mode(blending_mode_arg), vertices(vertices_arg)
	{
		colors.emplace_back(color_arg);
	}

	Linelist(Draw_Layer drawing_layer_arg, Blend_Mode blending_mode_arg, vector<Vector2d> vertices_arg, vector<Color> vertex_colors_arg) :
		drawing_layer(drawing_layer_arg), blending_mode(blending_mode_arg), vertices(vertices_arg), colors(vertex_colors_arg)
	{}

	void Enqueue();

};

extern Linelist jump_node_lines;

enum class Light_Type
{
	point, tube, spotlight
};

class Light final
{
public:
	Color color;
	float intensity = 0;
	float falloff_exp = 1;
	Vector2d position1{0, 0};
	Vector2d position2{0, 0};
	float direction = 0;
	float cone_exp = 0;
	Light_Type type = Light_Type::point;
	bool disabled = true;
	double culling_threshold_distance = 0;

	Light()
	{}

	// point
	Light(bool disabled_arg,
		  Color color_arg, float intensity_arg, float falloff_exp_arg,
		  Vector2d position_arg) :
		disabled(disabled_arg),
		type(Light_Type::point),
		color(color_arg),
		intensity(intensity_arg),
		falloff_exp(falloff_exp_arg),
		position1(position_arg)
	{
		set_culling_threshold_distance();
	}

	// tube
	Light(bool disabled_arg,
		  Color color_arg, float intensity_arg, float falloff_exp_arg,
		  Vector2d position1_arg, Vector2d position2_arg) :
		disabled(disabled_arg),
		type(Light_Type::tube),
		color(color_arg),
		intensity(intensity_arg),
		falloff_exp(falloff_exp_arg),
		position1(position1_arg),
		position2(position2_arg)
	{
		set_culling_threshold_distance();
	}

	// spotlight
	Light(bool disabled_arg,
		  Color color_arg, float intensity_arg, float falloff_exp_arg,
		  Vector2d position_arg,
		  float direction_arg, float cone_exp_arg) :
		disabled(disabled_arg),
		type(Light_Type::spotlight),
		color(color_arg),
		intensity(intensity_arg),
		falloff_exp(falloff_exp_arg),
		position1(position_arg),
		direction(direction_arg),
		cone_exp(cone_exp_arg)
	{
		set_culling_threshold_distance();
	}

	void set_culling_threshold_distance();

	void Enqueue();
};

class Particle
{
public:
	Sprite_Translatable_Only sprite;
	int lifetime;
	Vector2d velocity;

	Particle(Vector2d position_arg, Vector2d scaling_arg, Color color_arg, Draw_Layer drawing_layer_arg,
			 int lifetime_arg, Vector2d velocity_arg) :
		sprite(Shader_Lighting_Mode::no_lighting, color_arg, drawing_layer_arg, name_texture_atlas_subrect_map.at("particle"), Blend_Mode::Additive,
			   position_arg, 0.0, scaling_arg),
		lifetime(lifetime_arg),
		velocity(velocity_arg)
	{}

	void Step()
	{
		sprite.translate(velocity);
		lifetime -= 1;
	}
};

class Effect
{
public:
	Sprite_Translatable_Only sprite;
	Vector2d velocity;
	Light light;

	Effect()
	{}

	Effect(Vector2d position_arg, double rotation_arg, Vector2d scaling_arg, Color color_arg, Animation* animation_arg, Blend_Mode blending_mode_arg, Draw_Layer draw_layer_arg,
		   Vector2d velocity_arg, bool light_disabled_arg = true, const float light_falloff_exponent_arg = 0.0f, const Color& light_diffuse_arg = Color{0.0f, 0.0f, 0.0f}, float light_intensity_arg = 0.0f) :
		sprite(Shader_Lighting_Mode::no_lighting, color_arg, draw_layer_arg, *animation_arg, blending_mode_arg,
			   position_arg, rotation_arg, scaling_arg),
		velocity(velocity_arg),
		light(light_disabled_arg, light_diffuse_arg, light_intensity_arg, light_falloff_exponent_arg, position_arg)
	{
		Animation& animation = get<Animation>(sprite.graphics);
		animation.looping = false;
	}

	void Step();
};

class Vertex final
{
public:
	int32_t texture_ID;
	int32_t lighting_mode; // 0: normal lighting,  1: no lighting
	XMFLOAT2 position;

	XMFLOAT4 color;

	XMFLOAT2 uv_diffuse;
	XMFLOAT2 uv_glow;

	Vertex(const int32_t texture_ID_arg, const int32_t lighting_mode_arg, XMFLOAT2 position_arg,
		   Color color_arg,
		   XMFLOAT2 uv_diffuse_arg, XMFLOAT2 uv_glow_arg) :
		texture_ID(texture_ID_arg),
		lighting_mode(lighting_mode_arg),
		position(position_arg),

		color(color_arg.getXMFLOAT4()),

		uv_diffuse(uv_diffuse_arg),
		uv_glow(uv_glow_arg)
	{}
};

template<typename Context>
void draw_vertex_batches(Context& context, ID3D11Buffer* vertex_buffer, ID3D11Buffer* index_buffer,
	std::span<const Vertex> vertices, Topology_Type topology)
{
	if (vertices.empty()) return;
	const bool indexed = topology == Topology_Type::Trianglelist;
	const size_t vertices_per_primitive = indexed ? 4 : 2;
	if (vertices.size() % vertices_per_primitive)
		throw std::runtime_error("Draw batch contains an incomplete primitive");
	if (!vertex_buffer || (indexed && !index_buffer))
		throw std::runtime_error("Missing draw buffer");

	// The index pattern starts at vertex zero. Each discard upload reuses its complete prefix.
	D3D11_BUFFER_DESC desc{};
	vertex_buffer->GetDesc(&desc);
	size_t capacity = desc.ByteWidth / sizeof(Vertex) / vertices_per_primitive;
	if (indexed)
	{
		index_buffer->GetDesc(&desc);
		capacity = min(capacity, desc.ByteWidth / sizeof(DWORD) / 6);
	}
	if (!capacity) throw std::runtime_error("Draw buffer cannot hold one primitive");

	const UINT stride = sizeof(Vertex);
	const UINT offset = 0;
	context.IASetVertexBuffers(0, 1, &vertex_buffer, &stride, &offset);
	if (indexed) context.IASetIndexBuffer(index_buffer, DXGI_FORMAT_R32_UINT, 0);
	while (!vertices.empty())
	{
		const auto primitives = min(capacity, vertices.size() / vertices_per_primitive);
		const auto batch = vertices.first(primitives * vertices_per_primitive);
		const auto draw_count = indexed ? primitives * 6 : batch.size();
		if (draw_count > std::numeric_limits<UINT>::max())
			throw std::runtime_error("Draw count exceeds Direct3D limit");

		D3D11_MAPPED_SUBRESOURCE mapped{};
		check_hresult(context.Map(vertex_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Map vertex buffer");
		if (!mapped.pData)
		{
			context.Unmap(vertex_buffer, 0);
			throw std::runtime_error("Map returned an empty vertex buffer");
		}
		std::memcpy(mapped.pData, batch.data(), batch.size_bytes());
		context.Unmap(vertex_buffer, 0);

		if (indexed) context.DrawIndexed(static_cast<UINT>(draw_count), 0, 0);
		else context.Draw(static_cast<UINT>(draw_count), 0);
		vertices = vertices.subspan(batch.size());
	}
}

class Drawing_Layer
{
public:
	vector<Vertex> trianglelist_opaque;
	vector<Vertex> trianglelist_alpha;
	vector<Vertex> trianglelist_additive;

	vector<Vertex> linelist_additive;
	vector<Vertex> linelist_opaque;

	void Draw()
	{
		D3D11_Device_Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		draw_vertices(trianglelist_opaque, Topology_Type::Trianglelist);
		D3D11_Device_Context->OMSetBlendState(Blend_Alpha.Get(), nullptr, 0xffffffff);
		draw_vertices(trianglelist_alpha, Topology_Type::Trianglelist);
		D3D11_Device_Context->OMSetBlendState(Blend_Add.Get(), nullptr, 0xffffffff);
		draw_vertices(trianglelist_additive, Topology_Type::Trianglelist);

		D3D11_Device_Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
		draw_vertices(linelist_additive, Topology_Type::Linelist);
		D3D11_Device_Context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
		draw_vertices(linelist_opaque, Topology_Type::Linelist);
	}

private:
	void draw_vertices(vector<Vertex>& vertices, Topology_Type topology)
	{
		draw_vertex_batches(*D3D11_Device_Context.Get(), VertexBuffer.Get(), IndexBuffer.Get(), vertices, topology);
		vertices.clear();
	}
};

extern vector<Drawing_Layer> Drawing_Layers; //from back to front (Painter's algorithm)

ComPtr<ID3D11ShaderResourceView> load_texture(const fs::path& path, Vector2i expected);

class Texture_Atlas final
{
public:
	const int id;
	string name;
	Vector2i dimensions;

	ComPtr<ID3D11ShaderResourceView> resource_view;

	Texture_Atlas(int slot, const string& name_arg, const fs::path& path_arg, Vector2i dimensions_arg) :
		id(slot),
		name(name_arg),
		dimensions(dimensions_arg)
	{
		resource_view = load_texture(path_arg, dimensions);
	}
};

class Texture_Animated final
{
public:
	const int id;
	string name;
	Vector2i dimensions;

	float animation_speed;
	const Vector2i frame_dimensions;
	vector<FloatRect> frames;

	ComPtr<ID3D11ShaderResourceView> resource_view;

	Texture_Animated(int slot, const string& name_arg, const fs::path& path_arg, Vector2i dimensions_arg, const int last_frame_index_arg, const float animation_speed_arg,
					 Vector2i frame_dimensions_arg) :
		Texture_Animated(slot, name_arg, dimensions_arg, last_frame_index_arg, animation_speed_arg, frame_dimensions_arg)
	{
		resource_view = load_texture(path_arg, dimensions);
	}

	// Frame metadata can be used without a graphics device in simulation tests.
	Texture_Animated(int slot, const string& name_arg, Vector2i dimensions_arg, int last_frame_index_arg,
					 float animation_speed_arg, Vector2i frame_dimensions_arg) :
		id(slot),
		name(name_arg),
		dimensions(dimensions_arg),
		animation_speed(animation_speed_arg),
		frame_dimensions(frame_dimensions_arg)
	{
		const int number_of_frames = last_frame_index_arg + 1;
		frames.reserve(number_of_frames);

		for (int i = 0; i < number_of_frames; i++)
		{
			FloatRect frame_subrect = compute_frame_subrect(i);
			frames.emplace_back(frame_subrect);
		}
	}

	FloatRect compute_frame_subrect(int frame_index) const
	{
		// Atlas UVs are normalized across the whole texture.

		const double hor_step_size = double(frame_dimensions.x) / double(dimensions.x);
		const double ver_step_size = double(frame_dimensions.y) / double(dimensions.y);
		const double frames_per_row = double(dimensions.x) / double(frame_dimensions.x);

		const int frame_row = floor(double(frame_index) / frames_per_row);
		const int frame_column = floor(double(frame_index) - (double(frame_row) * frames_per_row));

		FloatRect frame_subrect;
		frame_subrect.topleft.x = hor_step_size * frame_column;
		frame_subrect.topleft.y = ver_step_size * frame_row;
		frame_subrect.size.x = hor_step_size;
		frame_subrect.size.y = ver_step_size;

		return frame_subrect;
	}
};

// Maps and sprites retain addresses until shutdown. Appending to a deque preserves them.
extern std::deque<Texture_Atlas> Texture_Atlases;
extern std::deque<Texture_Animated> Animated_Textures;
extern std::deque<Texture_Atlas_Subrect> Texture_Atlas_Subrects;
extern std::deque<Animation> Animations;

int next_texture_slot();
void bind_textures();

// Three 16-byte registers per light. The count occupies one more register for the entire buffer.
class GpuLight final
{
public:
	XMFLOAT3 color;
	float falloff_exp;

	XMFLOAT2 position1;
	XMFLOAT2 position2;

	float direction;
	float cone_exp;
	float type;
	float padding;

};

class PS_Constant_Buffer final
{
public:
	array<GpuLight, MAX_LIGHTS> Lights;
	DirectX::XMINT4 number_of_active_lights; //only the first int is used, the rest is padding
};
extern PS_Constant_Buffer pixel_shader_constants;

static_assert(sizeof(Vertex) == 48 && offsetof(Vertex, texture_ID) == 0 && offsetof(Vertex, lighting_mode) == 4);
static_assert(offsetof(Vertex, position) == 8 && offsetof(Vertex, color) == 16);
static_assert(offsetof(Vertex, uv_diffuse) == 32 && offsetof(Vertex, uv_glow) == 40);
static_assert(sizeof(GpuLight) == 48 && offsetof(GpuLight, falloff_exp) == 12);
static_assert(offsetof(GpuLight, position1) == 16 && offsetof(GpuLight, position2) == 24);
static_assert(offsetof(GpuLight, direction) == 32 && offsetof(GpuLight, type) == 40);
static_assert(offsetof(PS_Constant_Buffer, number_of_active_lights) == MAX_LIGHTS * sizeof(GpuLight));
static_assert(sizeof(PS_Constant_Buffer) == MAX_LIGHTS * sizeof(GpuLight) + 16);
static_assert(sizeof(PS_Constant_Buffer) <= D3D11_REQ_CONSTANT_BUFFER_ELEMENT_COUNT * 16);

enum class Key_Event
{
	None, Pressed, Released
};

enum class Mouse_Button
{
	Left, Right, Wheel
};

class Key final
{
public:
	const int code;
	bool pressed_down = false;
	nanoseconds hold_time{};
	bool wait_for_release = false;
	Key_Event key_event = Key_Event::None;

	Key(const int code_arg, vector<Key*>& key_ptrs_arg) :
		code(code_arg)
	{
		key_ptrs_arg.emplace_back(this);
	}

	void invalidate()
	{
		pressed_down = false;
		key_event = Key_Event::None;
		hold_time = {};
		wait_for_release = true;
	}

	void sample(bool down, nanoseconds elapsed)
	{
		// A button held across a focus loss cannot finish a click in this window.
		key_event = Key_Event::None;
		if (wait_for_release)
		{
			wait_for_release = down;
			return;
		}
		if (down != pressed_down) key_event = down ? Key_Event::Pressed : Key_Event::Released;
		hold_time = down ? hold_time + elapsed : nanoseconds{};
		pressed_down = down;
	}
};

class Mouse final
{
public:
	Vector2f screen_position_in_pixels; //screen center at (0, 0)
	Vector2f screen_position_for_imgui; //topleft screen corner at (0, 0)
	Vector2f screen_position_normalized{0, 0};
	optional<Vector2d> drag_origin;
	Vector2f drag_start_normalized{0, 0};
	Vector2d world_position;
	const float sensitivity = 1.0f;

	ComPtr<IDirectInputDevice8> DIMouse;
	DIMOUSESTATE current_state{};
	bool sample_valid = false;

	vector<Key*> Key_ptrs;

	Key Left_Button = Key(0, Key_ptrs);
	Key Right_Button = Key(1, Key_ptrs);
	Key Wheel = Key(2, Key_ptrs);

	float wheel_turns = 0;

	Mouse()
	{}

	void invalidate();
	void Refresh_Key_State(nanoseconds elapsed);
	void Refresh_Movement();
	void update_world_position();
};

extern Mouse mouse;

class Keyboard final
{
public:
	ComPtr<IDirectInputDevice8> DIKeyboard;
	BYTE current_state[256]{};

	vector<Key*> Key_ptrs;

	Key Key_BACKSPACE = Key(DIK_BACKSPACE, Key_ptrs);
	Key Key_LCONTROL = Key(DIK_LCONTROL, Key_ptrs);
	Key Key_LSHIFT = Key(DIK_LSHIFT, Key_ptrs);
	Key Key_TAB = Key(DIK_TAB, Key_ptrs);
	Key Key_ADD = Key(DIK_ADD, Key_ptrs);
	Key Key_SUBTRACT = Key(DIK_SUBTRACT, Key_ptrs);
	Key Key_PGDN = Key(DIK_PGDN, Key_ptrs);
	Key Key_RIGHT = Key(DIK_RIGHT, Key_ptrs);
	Key Key_LEFT = Key(DIK_LEFT, Key_ptrs);
	Key Key_UP = Key(DIK_UP, Key_ptrs);
	Key Key_DOWN = Key(DIK_DOWN, Key_ptrs);
	Key Key_RETURN = Key(DIK_RETURN, Key_ptrs);
	Key Key_LALT = Key(DIK_LMENU, Key_ptrs);

	Key Key_A = Key(DIK_A, Key_ptrs);
	Key Key_B = Key(DIK_B, Key_ptrs);
	Key Key_D = Key(DIK_D, Key_ptrs);
	Key Key_E = Key(DIK_E, Key_ptrs);
	Key Key_F = Key(DIK_F, Key_ptrs);
	Key Key_F1 = Key(DIK_F1, Key_ptrs);
	Key Key_G = Key(DIK_G, Key_ptrs);
	Key Key_H = Key(DIK_H, Key_ptrs);
	Key Key_I = Key(DIK_I, Key_ptrs);
	Key Key_J = Key(DIK_J, Key_ptrs);
	Key Key_K = Key(DIK_K, Key_ptrs);
	Key Key_L = Key(DIK_L, Key_ptrs);
	Key Key_M = Key(DIK_M, Key_ptrs);
	Key Key_N = Key(DIK_N, Key_ptrs);
	Key Key_O = Key(DIK_O, Key_ptrs);
	Key Key_Q = Key(DIK_Q, Key_ptrs);
	Key Key_R = Key(DIK_R, Key_ptrs);
	Key Key_S = Key(DIK_S, Key_ptrs);
	Key Key_T = Key(DIK_T, Key_ptrs);
	Key Key_U = Key(DIK_U, Key_ptrs);
	Key Key_V = Key(DIK_V, Key_ptrs);
	Key Key_W = Key(DIK_W, Key_ptrs);
	Key Key_X = Key(DIK_X, Key_ptrs);
	Key Key_Y = Key(DIK_Y, Key_ptrs);
	Key Key_Z = Key(DIK_Z, Key_ptrs);

	Key Key_0 = Key(DIK_NUMPAD0, Key_ptrs);
	Key Key_1 = Key(DIK_NUMPAD1, Key_ptrs);
	Key Key_2 = Key(DIK_NUMPAD2, Key_ptrs);
	Key Key_3 = Key(DIK_NUMPAD3, Key_ptrs);
	Key Key_4 = Key(DIK_NUMPAD4, Key_ptrs);
	Key Key_5 = Key(DIK_NUMPAD5, Key_ptrs);
	Key Key_6 = Key(DIK_NUMPAD6, Key_ptrs);
	Key Key_7 = Key(DIK_NUMPAD7, Key_ptrs);
	Key Key_8 = Key(DIK_NUMPAD8, Key_ptrs);
	Key Key_9 = Key(DIK_NUMPAD9, Key_ptrs);

	void invalidate();
	void Refresh_Key_State(nanoseconds elapsed);

	Keyboard()
	{}
};

extern Keyboard keyboard;

// Render targets and input use the configured client size throughout the session.
inline constexpr DWORD game_window_style = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);

inline constexpr const char* required_atlas_regions[] = {
	"background_milkyway_4K", "beam", "faustus", "faustus_glow", "hex", "icon_cruiser",
	"icon_node", "icon_planet", "marker", "mass_driver", "missile", "particle",
	"planet", "star_yellow", "white"
};

struct Application_Lifetime
{
	Application_Lifetime() { check_hresult(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "CoInitializeEx"); }
	Application_Lifetime(const Application_Lifetime&) = delete;
	Application_Lifetime& operator=(const Application_Lifetime&) = delete;
	~Application_Lifetime()
	{
		CleanUp();
		CoUninitialize();
	}
};

vector<Vector2d> CollisionPolygonToSpriteCoords(const vector<Vector2d>& polygon_arg, Vector2d texture_size_arg);
Vector2f WorldToScreenPixel(Vector2d world_point);
Vector2d ScreenPixelToWorld(Vector2f screen_px_point);
Vector2f ScreenPixelToImguiCoords(Vector2f pixel);
array<Vector2d, 4> sprite_corners(const Matrix3x3d& transform, Vector2d origin);
RECT fit_window(Vector2i& client, RECT work, RECT frame);
ComPtr<ID3DBlob> load_shader(const fs::path& path);
void Load_Texture_Atlas(const string& name, const fs::path& texture_path, const fs::path& json_path,
						std::span<const char* const> required_regions = {});
void Load_Texture_Animated(const string& name, const fs::path& texture_path, Vector2i dimensions,
						   int last_frame, float speed, Vector2i frame_size, bool looping);
void LoadResources();
Frame_Pacing frame_pacing_for(double cap, const string& source = "settings.json");
void Parse_data(const fs::path& settings_path = runtime_root() / "settings.json",
				const fs::path& stars_path = runtime_root() / "stars.json");
void interrupt_frame_clock();
bool drain_window_messages();
