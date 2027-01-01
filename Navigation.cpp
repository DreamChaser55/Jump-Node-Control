#include "Navigation.h"

// Ranges are in meters. Aim beyond the inclusive field boundary so rounding at
// astronomical coordinates cannot place the ship back inside the same field.
constexpr double jump_clearance = 100.0;

std::optional<Vector2d> jump_approach_point(Vector2d start, Vector2d goal, Vector2d center, double radius)
{
	// Trace backwards from the inhibited goal to the near edge of the safety margin.
	const double safe_radius = radius + jump_clearance;
	if (!point_in_circle(goal, center, radius) || point_in_circle(start, center, safe_radius))
		return std::nullopt;

	const auto direction = (start - goal).get_normalized();
	const auto offset = center - goal;
	const double perpendicular = vector_cross_product(offset, direction);
	const double half_chord = std::sqrt(std::max(0.0, safe_radius * safe_radius - perpendicular * perpendicular));
	const auto approach = goal + direction * (vector_dot_product(offset, direction) + half_chord);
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
