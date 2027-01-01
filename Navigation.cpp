#include "Navigation.h"

// Ranges are in meters. Aim beyond the inclusive field boundary so rounding at
// astronomical coordinates cannot place the ship back inside the same field.
constexpr double jump_clearance = 100.0;

std::optional<Vector2d> jump_approach_point(Vector2d start, Vector2d goal, Vector2d center, double radius)
{
	const InhibitionCircle field{center, radius};
	return jump_approach_point(start, goal, std::span{&field, 1});
}

std::optional<Vector2d> jump_approach_point(Vector2d start, Vector2d goal, std::span<const InhibitionCircle> fields)
{
	// Intervals are distances along the ray from the inhibited endpoint toward the other one.
	if (start == goal) return std::nullopt;
	const auto direction = (start - goal).get_normalized();
	std::vector<std::pair<double, double>> intervals;
	bool inhibited = false;
	for (const auto& [center, radius] : fields)
	{
		if (!std::isfinite(radius) || radius < 0) continue;
		inhibited |= point_in_circle(goal, center, radius);
		const double safe = radius + jump_clearance;
		const auto offset = center - goal;
		const double perpendicular = std::abs(vector_cross_product(offset, direction));
		if (perpendicular > safe) continue;
		const double half = std::sqrt((safe - perpendicular) * (safe + perpendicular));
		const double along = vector_dot_product(offset, direction);
		if (along + half >= 0) intervals.emplace_back(along - half, along + half);
	}
	if (!inhibited) return std::nullopt;

	// Only the connected interval containing the goal needs to be traversed by sublight.
	std::sort(intervals.begin(), intervals.end());
	double edge = 0;
	for (const auto& [enter, exit] : intervals)
	{
		if (enter > edge) break;
		edge = std::max(edge, exit);
	}
	if (edge >= point_distance(start, goal)) return std::nullopt;
	const auto approach = goal + direction * edge;
	if (point_distance(approach, goal) >= point_distance(start, goal) || approach == goal)
		return std::nullopt;
	return approach;
}

std::optional<Vector2d> next_jump_waypoint(Vector2d start, Vector2d goal, double max_range)
{
	const double distance = point_distance(start, goal);
	if (!(max_range > 0) || !(distance > max_range) || !std::isfinite(distance)) return std::nullopt;

	// Leave 2% range for rounding. A leg must make progress even at large coordinates.
	const auto waypoint = start + (goal - start) * (max_range * 0.98 / distance);
	if (point_distance(waypoint, goal) >= distance || point_distance(start, waypoint) > max_range)
		return std::nullopt;
	return waypoint;
}
