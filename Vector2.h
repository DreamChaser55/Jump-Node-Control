#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <limits>
#include <optional>
#include <utility>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
#include "Utilities.h"

// Promote pixel coordinates before subtraction, multiplication or division.
template<class T>
using geometry_scalar = std::conditional_t<std::integral<T>, double, T>;

///  Class template for manipulating 2-dimensional vectors
template <typename T>
class Vector2
{
public:
	T x{};
	T y{};

	constexpr Vector2() = default;

	constexpr Vector2(T X, T Y) :
		x(X),
		y(Y)
	{}

	// Template constructor to copy from a Vector2 with a different template argument U
	template <typename U>
	constexpr Vector2(const Vector2<U>& other) :
		x(static_cast<T>(other.x)),
		y(static_cast<T>(other.y))
	{}

	// Member functions

	string get_string() const
	{
		return "x: " + std::to_string(x) + " | " + "y: " + std::to_string(y);
	}

	auto get_length() const
	{
		return std::hypot(x, y);
	}

	geometry_scalar<T> get_squared_length() const
	{
		return geometry_scalar<T>(x) * x + geometry_scalar<T>(y) * y;
	}

	// A zero displacement has no direction. Normalizing or rescaling it leaves it at zero.
	Vector2 get_normalized() const requires std::floating_point<T>
	{
		const T length = get_length();
		return length == 0 ? Vector2{} : Vector2{x / length, y / length};
	}

	void normalize() requires std::floating_point<T> { *this = get_normalized(); }

	Vector2 get_resized(T size) const requires std::floating_point<T>
	{
		return get_normalized() * size;
	}

	void resize(T size) requires std::floating_point<T> { *this = get_resized(size); }

	Vector2 rotated_deg(T angle) const requires std::floating_point<T>
	{
		const T radians = static_cast<T>(deg_to_rad(angle));
		const T c = std::cos(radians), s = std::sin(radians);
		return {c * x - s * y, s * x + c * y};
	}

	void rotate_deg(T angle) requires std::floating_point<T> { *this = rotated_deg(angle); }

	Vector2<T> get_perpendicular_right() const
	{
		return Vector2<T>(y, -x);
	}

	Vector2<T> get_perpendicular_left() const
	{
		return Vector2<T>(-y, x);
	}

	Vector2<T> get_negated() const
	{
		return Vector2<T>(-x, -y);
	}

	void negate()
	{
		x = -x;
		y = -y;
	}
};

// Arithmetic is component-wise. Equality compares both coordinates exactly.
// Operator definitions

template <typename T>
Vector2<T> operator -(const Vector2<T>& right)
{
	return Vector2<T>(-right.x, -right.y);
}

template <typename T>
Vector2<T>& operator +=(Vector2<T>& left, const Vector2<T>& right)
{
	left.x += right.x;
	left.y += right.y;

	return left;
}

template <typename T>
Vector2<T>& operator -=(Vector2<T>& left, const Vector2<T>& right)
{
	left.x -= right.x;
	left.y -= right.y;

	return left;
}

template <typename T>
Vector2<T> operator +(const Vector2<T>& left, const Vector2<T>& right)
{
	return Vector2<T>(left.x + right.x, left.y + right.y);
}

template <typename T>
Vector2<T> operator -(const Vector2<T>& left, const Vector2<T>& right)
{
	return Vector2<T>(left.x - right.x, left.y - right.y);
}

template <typename T>
Vector2<T> operator *(const Vector2<T>& left, T right)
{
	return Vector2<T>(left.x * right, left.y * right);
}

template <typename T>
Vector2<T> operator *(T left, const Vector2<T>& right)
{
	return Vector2<T>(right.x * left, right.y * left);
}

template <typename T>
Vector2<T>& operator *=(Vector2<T>& left, T right)
{
	left.x *= right;
	left.y *= right;

	return left;
}

template <typename T>
Vector2<T> operator /(const Vector2<T>& left, T right)
{
	return Vector2<T>(left.x / right, left.y / right);
}

template <typename T>
Vector2<T>& operator /=(Vector2<T>& left, T right)
{
	left.x /= right;
	left.y /= right;

	return left;
}

template <typename T>
bool operator ==(const Vector2<T>& left, const Vector2<T>& right)
{
	return (left.x == right.x) and (left.y == right.y);
}

template <typename T>
bool operator !=(const Vector2<T>& left, const Vector2<T>& right)
{
	return (left.x != right.x) or (left.y != right.y);
}

// Define the most common types
typedef Vector2<int>          Vector2i;
typedef Vector2<unsigned int> Vector2u;
typedef Vector2<float>        Vector2f;
typedef Vector2<double>       Vector2d;

// Vector functions:

//angle in radians to vector
template <typename T>
Vector2<geometry_scalar<T>> angle_rad_to_vector(T angle)
{
	return {std::cos(angle), std::sin(angle)};
}

//vector to angle in radians
template <typename T>
geometry_scalar<T> vector_to_angle_rad(Vector2<T> vect)
{
	return std::atan2(vect.y, vect.x);
}

// vector_dot_product product: returns positive or negative T, 0.0 for perpendicular
template <typename T>
geometry_scalar<T> vector_dot_product(const Vector2<T>& vector1, const Vector2<T>& vector2)
{
	return geometry_scalar<T>(vector1.x) * vector2.x + geometry_scalar<T>(vector1.y) * vector2.y;
}

// vector_cross_product product: returns positive or negative T, 0.0 for parallel / antiparallel
template <typename T>
geometry_scalar<T> vector_cross_product(const Vector2<T>& vector1, const Vector2<T>& vector2)
{
	return geometry_scalar<T>(vector1.x) * vector2.y - geometry_scalar<T>(vector1.y) * vector2.x;
}

// Positive rotation turns +X toward +Y (clockwise on a Y-down screen).
// Treat a missing direction as zero rotation.
template <std::floating_point T>
T angle_between_vectors_signed_rad(const Vector2<T>& from, const Vector2<T>& to)
{
	if (from == Vector2<T>{} || to == Vector2<T>{}) return T{};
	return std::atan2(vector_cross_product(from, to), vector_dot_product(from, to));
}

template <std::floating_point T>
T angle_between_vectors_signed_deg(const Vector2<T>& from, const Vector2<T>& to)
{
	return static_cast<T>(rad_to_deg(angle_between_vectors_signed_rad(from, to)));
}

template <std::floating_point T>
T angle_between_vectors_rad(const Vector2<T>& from, const Vector2<T>& to)
{
	return std::abs(angle_between_vectors_signed_rad(from, to));
}

template <std::floating_point T>
T angle_between_vectors_deg(const Vector2<T>& from, const Vector2<T>& to)
{
	return std::abs(angle_between_vectors_signed_deg(from, to));
}

// Calculate the distance between two points
template <typename T>
geometry_scalar<T> point_distance(const Vector2<T>& point1, const Vector2<T>& point2)
{
	using V = Vector2<geometry_scalar<T>>;
	return (V(point1) - V(point2)).get_length();
}

//squared distance between 2 points - more efficient, use for comparisons
template <typename T>
geometry_scalar<T> point_squared_distance(const Vector2<T>& point1, const Vector2<T>& point2)
{
	using V = Vector2<geometry_scalar<T>>;
	return (V(point1) - V(point2)).get_squared_length();
}

template <std::floating_point T>
Vector2<T> vector_projected(const Vector2<T>& value, Vector2<T> axis)
{
	axis.normalize();
	return vector_dot_product(value, axis) * axis;
}

// A line or segment with coincident endpoints represents a single point.
template <std::floating_point T>
T projection_parameter(Vector2<T> start, Vector2<T> end, Vector2<T> point)
{
	const auto direction = end - start;
	const T squared = direction.get_squared_length();
	return squared == 0 ? T{} : vector_dot_product(point - start, direction) / squared;
}

template <std::floating_point T>
Vector2<T> findClosestPointOnLineSegment(Vector2<T> start, Vector2<T> end, Vector2<T> point)
{
	const T t = std::clamp(projection_parameter(start, end, point), T{}, T{1});
	if (t == 1) return end;
	return start + t * (end - start);
}

template <std::floating_point T>
Vector2<T> findClosestPointOnLine(Vector2<T> start, Vector2<T> end, Vector2<T> point)
{
	return start + projection_parameter(start, end, point) * (end - start);
}

template <std::floating_point T>
T point_to_line_segment_distance(Vector2<T> start, Vector2<T> end, Vector2<T> point)
{
	return point_distance(point, findClosestPointOnLineSegment(start, end, point));
}

// Return the part of the infinite line inside the disk in units of (b - a).
// Use the area of the triangle relative to the center so reversing a tangent
// does not change the result through rounding of a projected world position.
template <std::floating_point T>
std::optional<std::pair<T, T>> line_circle_interval(Vector2<T> a, Vector2<T> b, Vector2<T> center, T radius)
{
	if (!(radius >= 0)) return std::nullopt;
	const auto delta = b - a;
	const T length = delta.get_length();
	const auto p = a - center, q = b - center;
	if (length == 0)
	{
		if (p.get_length() > radius) return std::nullopt;
		return std::pair{T{}, T{}};
	}
	// Recover the low bits lost in the product being subtracted.
	const T product = p.y * q.x;
	const T area = std::fma(p.x, q.y, -product) - std::fma(p.y, q.x, -product);
	const T distance = std::abs(area) / length;
	const T tolerance = 8 * std::numeric_limits<T>::epsilon() * std::max(radius, distance);
	if (distance > radius + tolerance) return std::nullopt;
	const T half = radius - distance <= tolerance ? T{} :
		std::sqrt((radius - distance) * (radius + distance));
	const T along = -vector_dot_product(p, delta / length);
	return std::pair{(along - half) / length, (along + half) / length};
}

template <std::floating_point T>
std::optional<std::pair<T, T>> segment_circle_interval(Vector2<T> a, Vector2<T> b, Vector2<T> center, T radius)
{
	auto interval = line_circle_interval(a, b, center, radius);
	if (!interval) return std::nullopt;
	const auto [enter, exit] = *interval;
	constexpr T tolerance = 8 * std::numeric_limits<T>::epsilon();
	if (exit < -tolerance || enter > 1 + tolerance) return std::nullopt;
	auto clip = [](T t) {
		if (t <= tolerance) return T{};
		if (t >= 1 - tolerance) return T{1};
		return t;
	};
	return std::pair{clip(enter), clip(exit)};
}

template <std::floating_point T>
bool line_intersects_circle(Vector2<T> a, Vector2<T> b, Vector2<T> center, T radius)
{
	return line_circle_interval(a, b, center, radius).has_value();
}

template <std::floating_point T>
bool line_segment_intersects_circle(Vector2<T> a, Vector2<T> b, Vector2<T> center, T radius)
{
	return segment_circle_interval(a, b, center, radius).has_value();
}

template <typename T>
Vector2<T> interpolatePointOnLineSegment(const Vector2<T>& segmentStart, const Vector2<T>& segmentEnd, const T interpolationRatio)
{
	Vector2<T> interpolatedPoint;
	interpolatedPoint.x = segmentStart.x + interpolationRatio * (segmentEnd.x - segmentStart.x);
	interpolatedPoint.y = segmentStart.y + interpolationRatio * (segmentEnd.y - segmentStart.y);
	return interpolatedPoint;
}

// Finds a point along a line segment at a specific distance from the start point
template <typename T>
Vector2<geometry_scalar<T>> projectPointAlongLineSegment(const Vector2<T>& segmentStart, const Vector2<T>& segmentEnd, const T distanceFromStart)
{
	const auto segmentLength = point_distance(segmentStart, segmentEnd);

	if (segmentLength == 0.0)
	{
		return segmentStart;
	}

	return interpolatePointOnLineSegment<geometry_scalar<T>>(segmentStart, segmentEnd, distanceFromStart / segmentLength);
}

// calculates whether a given point is inside the given circle
template<typename T>
inline bool point_in_circle(Vector2<T> point, Vector2<T> circle_center, T circle_radius)
{
	return point_distance(point, circle_center) <= circle_radius;
}

// Return the clipped segment in travel order. Tangency or a contained point yields one endpoint.
inline vector<Vector2d> line_segment_circle_overlap_points(Vector2d a, Vector2d b, Vector2d center, double radius)
{
	const auto interval = segment_circle_interval(a, b, center, radius);
	if (!interval) return {};
	const auto [enter, exit] = *interval;
	const auto first = enter == 0 ? a : enter == 1 ? b : a + enter * (b - a);
	if (enter == exit) return {first};
	return {first, exit == 1 ? b : a + exit * (b - a)};
}

// Collision polygons own their entire boundary, including horizontal edges and
// vertices. The half-open crossing rule below only prevents counting a vertex twice.
template <typename T>
bool point_in_polygon(const vector<Vector2<T>>& polygon, Vector2<T> point)
{
	if (polygon.size() < 3) return false;
	using S = geometry_scalar<T>;
	using V = Vector2<S>;
	const V p = point;
	V a = polygon.back();
	bool inside = false;
	for (const V b : polygon)
	{
		const auto edge = b - a;
		const S scale = std::max({std::abs(a.x), std::abs(a.y), std::abs(b.x), std::abs(b.y)});
		const S tolerance = 8 * std::numeric_limits<S>::epsilon() * scale;
		if (p.x >= std::min(a.x, b.x) - tolerance && p.x <= std::max(a.x, b.x) + tolerance &&
			p.y >= std::min(a.y, b.y) - tolerance && p.y <= std::max(a.y, b.y) + tolerance &&
			std::abs(vector_cross_product(edge, p - a)) <= tolerance * (std::abs(edge.x) + std::abs(edge.y)))
			return true;
		if ((a.y < p.y) != (b.y < p.y) && a.x + (p.y - a.y) / (b.y - a.y) * (b.x - a.x) < p.x)
			inside = !inside;
		a = b;
	}
	return inside;
}

// Equal areas of the annulus have equal probability. Normalize before squaring large radii.
template <std::floating_point T>
Vector2<T> random_point_inside_circle(Vector2<T> center, T radius, T inner)
{
	if (!std::isfinite(radius) || !std::isfinite(inner) || inner < 0 || radius < inner)
		throw std::invalid_argument("Invalid sampling radii");
	if (radius == 0) return center;
	const T angle = get_random_real_in_range(world_random, T{}, static_cast<T>(TAU));
	const T ratio = inner / radius;
	const T distance = radius * std::sqrt(std::lerp(ratio * ratio, T{1}, get_random_real_in_range(world_random, T{}, T{1})));
	return center + Vector2<T>{std::cos(angle), std::sin(angle)} * distance;
}

template <typename T>
T lerp_scalars(T start_value, T end_value, T factor)
{
	return start_value * (1.0 - factor) + end_value * factor;
}

//interpolate from start_vector to end_vector, according to factor in range 0-1
template <typename T>
Vector2<T> lerp_vectors(const Vector2<T> start_vector, const Vector2<T>& end_vector, T factor)
{
	return start_vector + (end_vector - start_vector) * factor;
}

//expects normalized angle in radians
inline void rotate_point_around_pivot(Vector2d& point, Vector2d pivot, double angle_rad)
{
	const double sin_value = sin(angle_rad);
	const double cos_value = cos(angle_rad);

	// translate point back to origin:
	point.x -= pivot.x;
	point.y -= pivot.y;

	// rotate point
	const double rotated_x = point.x * cos_value - point.y * sin_value;
	const double rotated_y = point.x * sin_value + point.y * cos_value;

	// translate point back:
	point.x = rotated_x + pivot.x;
	point.y = rotated_y + pivot.y;
}
