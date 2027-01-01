#pragma once

#include <algorithm>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>
#include "Vector2.h"

// Each edge costs one jump. A route excludes the origin and includes the destination.
// The caller enumerates outgoing links so the search has no dependency on game entities.
template<class Node, class VisitNeighbors>
std::optional<std::vector<Node>> shortest_route(Node origin, Node destination, VisitNeighbors visit_neighbors)
{
	std::unordered_map<Node, Node> previous{{origin, origin}};
	std::vector<Node> pending{origin};
	for (size_t i = 0; i < pending.size(); ++i)
	{
		const auto system = pending[i];
		if (system == destination)
		{
			std::vector<Node> route;
			for (auto step = destination; step != origin; step = previous.at(step))
				route.push_back(step);
			std::reverse(route.begin(), route.end());
			return route;
		}
		visit_neighbors(system, [&](Node next) {
			if (previous.emplace(next, system).second) pending.push_back(next);
		});
	}
	return std::nullopt;
}

struct InhibitionCircle
{
	Vector2d center;
	double radius;
};

std::optional<Vector2d> jump_approach_point(Vector2d start, Vector2d goal, std::span<const InhibitionCircle> fields);
std::optional<Vector2d> jump_approach_point(Vector2d start, Vector2d goal, Vector2d center, double radius);
std::optional<Vector2d> next_jump_waypoint(Vector2d start, Vector2d goal, double max_range);
