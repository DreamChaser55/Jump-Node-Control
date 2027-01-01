#pragma once

#include <algorithm>
#include <array>
#include <optional>
#include "Vector2.h"

template <typename T>
class Rect
{
	struct Bounds { T left, top, right, bottom; };

	Bounds bounds() const
	{
		auto other = topleft + size;
		return {std::min(topleft.x, other.x), std::min(topleft.y, other.y),
			std::max(topleft.x, other.x), std::max(topleft.y, other.y)};
	}

public:
	Vector2<T> topleft;
	Vector2<T> size;

	Rect() = default;
	Rect(Vector2<T> position, Vector2<T> extent) : topleft(position), size(extent) {}

	template <typename U>
	Rect(const Rect<U>& other) : topleft(other.topleft), size(other.size) {}

	bool operator==(const Rect&) const = default;

	// Picking is half-open so adjacent rectangles never both own a shared edge.
	bool contains_point(Vector2<T> point) const
	{
		const auto b = bounds();
		return b.left <= point.x && point.x < b.right && b.top <= point.y && point.y < b.bottom;
	}

	bool intersects_rect(const Rect& other) const
	{
		return get_intersection_with_rect(other).has_value();
	}

	std::optional<Rect> get_intersection_with_rect(const Rect& other) const
	{
		const auto a = bounds(), b = other.bounds();
		const Vector2<T> start{std::max(a.left, b.left), std::max(a.top, b.top)};
		const Vector2<T> end{std::min(a.right, b.right), std::min(a.bottom, b.bottom)};
		if (start.x >= end.x || start.y >= end.y) return std::nullopt;
		return Rect{start, end - start};
	}

	// For rendering, keep segments that touch a corner or lie on the viewport boundary.
	std::optional<std::pair<double, double>> clip_line_segment(Vector2<T> a, Vector2<T> b) const
	{
		const auto box = bounds();
		double enter = 0, exit = 1;
		auto clip = [&](double start, double end, double low, double high) {
			if (start == end) return low <= start && start <= high;
			double first = (low - start) / (end - start);
			double last = (high - start) / (end - start);
			if (first > last) std::swap(first, last);
			enter = std::max(enter, first);
			exit = std::min(exit, last);
			return enter <= exit;
		};
		if (!clip(a.x, b.x, box.left, box.right) || !clip(a.y, b.y, box.top, box.bottom))
			return std::nullopt;
		return std::pair{enter, exit};
	}

	bool intersects_line_segment(Vector2<T> a, Vector2<T> b) const
	{
		return clip_line_segment(a, b).has_value();
	}
};

using IntRect = Rect<int>;
using FloatRect = Rect<float>;
using DoubleRect = Rect<double>;

template <typename T>
Rect<T> get_bounding_box(const std::array<Vector2<T>, 4>& points)
{
	// Compute the bounding rectangle of the 4 points
	T left = points[0].x;
	T top = points[0].y;
	T right = points[0].x;
	T bottom = points[0].y;

	for (int i = 1; i < 4; ++i)
	{
		if (points[i].x < left)   left = points[i].x;
		else if (points[i].x > right)  right = points[i].x;
		if (points[i].y < top)    top = points[i].y;
		else if (points[i].y > bottom) bottom = points[i].y;
	}

	return Rect<T>({left, top}, {right - left, bottom - top});
}
