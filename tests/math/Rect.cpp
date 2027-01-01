#include "../../Rect.h"
#include "suite.h"

void rectangle_intersection()
{
	const DoubleRect box{{1, 2}, {4, 6}};
	CHECK(!box.get_intersection_with_rect({{10, 4}, {2, 2}}));
	CHECK(!box.get_intersection_with_rect({{5, 2}, {1, 1}}));
	const DoubleRect other{{2, 3}, {5, 4}}, overlap{{2, 3}, {3, 4}};
	CHECK(box.get_intersection_with_rect(other) == overlap);
	CHECK(other.get_intersection_with_rect(box) == overlap);
}

void rectangle_bounds()
{
	const IntRect reversed{{10, 10}, {-10, -10}};
	CHECK(reversed.contains_point({3, 4}) && !reversed.contains_point({10, 4}));
	CHECK(reversed.intersects_line_segment({-2, 4}, {12, 4}));
	CHECK(reversed.intersects_line_segment({10, 12}, {10, 5}));
	CHECK(reversed.intersects_line_segment({10, 10}, {10, 10}));
	auto interval = reversed.clip_line_segment({15, 5}, {-5, 5});
	CHECK(interval && interval->first == .25 && interval->second == .75);
	auto corner = reversed.clip_line_segment({-1, 1}, {1, -1});
	CHECK(corner && corner->first == .5 && corner->second == .5);
	CHECK(!reversed.intersects_line_segment({-1, 0}, {-1, 12}));
	CHECK(!reversed.intersects_line_segment({4, -10}, {20, 1}));
	CHECK(!reversed.intersects_rect({{12, 2}, {-2, 3}}));
	CHECK(reversed.get_intersection_with_rect({{4, 4}, {-2, -2}}) == IntRect({2, 2}, {2, 2}));
}
