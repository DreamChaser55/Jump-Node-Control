#include "../../Navigation.h"
#include "suite.h"

void route_planning()
{
	const std::vector<std::vector<int>> lanes{{1, 2}, {0, 3}, {4}, {4}, {}, {}};
	auto neighbors = [&](int from, auto visit) {
		for (int to : lanes.at(from)) visit(to);
	};
	CHECK(shortest_route(0, 0, neighbors)->empty());
	CHECK(!shortest_route(0, 5, neighbors));
	CHECK(shortest_route(0, 4, neighbors) == std::vector<int>({2, 4}));
}

void jump_planning()
{
	CHECK(!jump_approach_point({5050, 0}, {}, {}, 5000));
	CHECK(jump_approach_point({6150, 0}, {}, {}, 5000) == Vector2d(5100, 0));
	CHECK(!next_jump_waypoint({}, {1000, 0}, 1000));
	CHECK(!next_jump_waypoint({}, {1000, 0}, 0));
	CHECK(!next_jump_waypoint({1e16, 0}, {1e16 + 8, 0}, 1));
	CHECK(next_jump_waypoint({}, {10000, 0}, 1000) == Vector2d(980, 0));
}
