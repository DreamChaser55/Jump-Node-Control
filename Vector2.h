#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <stdexcept>
#include <string>
#include <vector>
#include "Utilities.h"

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

	T get_squared_length() const
	{
		return x * x + y * y;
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
Vector2<T> angle_rad_to_vector(T angle)
{
	Vector2<T> result{cos(angle), sin(angle)};
	return result;
}

//vector to angle in radians
template <typename T>
T vector_to_angle_rad(Vector2<T> vect)
{
	T angle = atan2(vect.y, vect.x);
	return angle;
}

// vector_dot_product product: returns positive or negative T, 0.0 for perpendicular
template <typename T>
T vector_dot_product(const Vector2<T>& vector1, const Vector2<T>& vector2)
{
	return (vector1.x * vector2.x) + (vector1.y * vector2.y);
}

// vector_cross_product product: returns positive or negative T, 0.0 for parallel / antiparallel
template <typename T>
T vector_cross_product(const Vector2<T>& vector1, const Vector2<T>& vector2)
{
	return (vector1.x * vector2.y) - (vector1.y * vector2.x);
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
T point_distance(const Vector2<T>& point1, const Vector2<T>& point2)
{
	return sqrt((point1.x - point2.x) * (point1.x - point2.x) + (point1.y - point2.y) * (point1.y - point2.y));
}

//squared distance between 2 points - more efficient, use for comparisons
template <typename T>
T point_squared_distance(const Vector2<T>& point1, const Vector2<T>& point2)
{
	return (point1.x - point2.x) * (point1.x - point2.x) + (point1.y - point2.y) * (point1.y - point2.y);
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

template <std::floating_point T>
bool line_intersects_circle(Vector2<T> a, Vector2<T> b, Vector2<T> center, T radius)
{
	return radius >= 0 && point_squared_distance(findClosestPointOnLine(a, b, center), center) <= radius * radius;
}

template <std::floating_point T>
bool line_segment_intersects_circle(Vector2<T> a, Vector2<T> b, Vector2<T> center, T radius)
{
	return radius >= 0 && point_squared_distance(findClosestPointOnLineSegment(a, b, center), center) <= radius * radius;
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
Vector2<T> projectPointAlongLineSegment(const Vector2<T>& segmentStart, const Vector2<T>& segmentEnd, const T distanceFromStart)
{
	T segmentLength = point_distance<T>(segmentStart, segmentEnd);

	if (segmentLength == 0.0)
	{
		return segmentStart;
	}

	T interpolationRatio = distanceFromStart / segmentLength;
	return interpolatePointOnLineSegment<T>(segmentStart, segmentEnd, interpolationRatio);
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
	if (!line_segment_intersects_circle(a, b, center, radius)) return {};
	const auto direction = b - a;
	const double squared = direction.get_squared_length();
	if (squared == 0) return {a};
	const double t = projection_parameter(a, b, center);
	const double perpendicular_sq = point_squared_distance(a + t * direction, center);
	const double half = std::sqrt(std::max(0., radius * radius - perpendicular_sq) / squared);
	const double enter = std::clamp(t - half, 0., 1.);
	const double exit = std::clamp(t + half, 0., 1.);
	const auto first = enter == 0 ? a : a + enter * direction;
	if (enter == exit) return {first};
	return {first, exit == 1 ? b : a + exit * direction};
}

template <typename T>
bool point_in_polygon(const vector<Vector2<T>>& collision_polygon_arg, const Vector2<T> point_arg)
{
	// This function uses the "ray casting" algorithm to determine if a point is inside a polygon.

	const int polygon_side_count = collision_polygon_arg.size();
	int   i, j = polygon_side_count - 1;
	bool  is_inside = false;

	for (i = 0; i < polygon_side_count; ++i)
	{
		if ((collision_polygon_arg[i].y < point_arg.y and collision_polygon_arg[j].y >= point_arg.y
			 or collision_polygon_arg[j].y < point_arg.y and collision_polygon_arg[i].y >= point_arg.y)
			and (collision_polygon_arg[i].x <= point_arg.x or collision_polygon_arg[j].x <= point_arg.x))
		{
			if (collision_polygon_arg[i].x + (point_arg.y - collision_polygon_arg[i].y) / (collision_polygon_arg[j].y - collision_polygon_arg[i].y) * (collision_polygon_arg[j].x - collision_polygon_arg[i].x)
				< point_arg.x)
			{
				is_inside = not is_inside;
			}
		}
		j = i;
	}

	return is_inside;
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
