#include "../../Vector2.h"
#include "suite.h"

template<class V>
concept CanNormalize = requires(V v) { v.normalize(); v.resize(1); };

void vector_defaults()
{
	static_assert(CanNormalize<Vector2d> && !CanNormalize<Vector2i>);
	Vector2i pixel;
	CHECK(pixel.get_string() == "x: 0 | y: 0");
	CHECK(pixel == Vector2i(0, 0));
	CHECK(std::abs(point_distance(pixel, {1, 1}) - std::sqrt(2.)) < 1e-14);
	CHECK(!point_in_circle(Vector2i(1, 1), pixel, 1));
	CHECK(point_squared_distance(Vector2i(-50000, 0), {50000, 0}) == 1e10);
	CHECK(point_distance(Vector2u(0, 0), {3, 4}) == 5);
	CHECK(vector_cross_product(Vector2u(0, 1), Vector2u(1, 0)) == -1);
	CHECK(vector_dot_product(Vector2i(50000, 0), Vector2i(50000, 0)) == 2.5e9);
	CHECK(std::abs(vector_to_angle_rad(Vector2i(1, 1)) - PI / 4) < 1e-14);
	CHECK(std::abs(projectPointAlongLineSegment(pixel, {3, 4}, 1).x - .6) < 1e-14);
	const vector<Vector2i> triangle{{0, 0}, {10, 0}, {0, 10}};
	CHECK(point_in_polygon(triangle, {2, 2}) && !point_in_polygon(triangle, {8, 8}));
	Vector2d zero;
	zero.normalize();
	zero.resize(10);
	CHECK(zero == Vector2d(0, 0));
	const auto before = world_random;
	CHECK(vector_projected(Vector2d{3, 4}, zero) == zero && before == world_random);
	CHECK(Vector2d(3, 4).get_resized(10) == Vector2d(6, 8));
	CHECK(std::abs(Vector2d(1, 0).rotated_deg(90).y - 1) < 1e-12);
}

void vector_angles()
{
	const Vector2d right{1, 0}, up{0, -1};
	CHECK(angle_between_vectors_deg(right, up) == 90);
	CHECK(angle_between_vectors_signed_deg(right, up) == -90);
	CHECK(angle_between_vectors_signed_deg(up, right) == 90);
	CHECK(std::abs(angle_between_vectors_rad(right, -right) - PI) < 1e-12);
	CHECK(angle_between_vectors_signed_rad(right, {}) == 0);
}

void segment_geometry()
{
	const Vector2d origin{}, center{3, 4};
	CHECK(!line_segment_intersects_circle(origin, origin, center, 1.));
	CHECK(!line_intersects_circle(origin, origin, center, 1.));
	CHECK(line_intersects_circle(origin, origin, center, 5.));
	CHECK(point_to_line_segment_distance(origin, origin, center) == 5);
	CHECK(findClosestPointOnLine(origin, origin, center) == origin);
	CHECK(line_segment_circle_overlap_points(origin, origin, origin, 1.).size() == 1);
	CHECK(line_segment_circle_overlap_points({-1, 1}, {1, 1}, origin, 1.).size() == 1);
	Vector2d a{-11, -23}, b{76, 93};
	for (int direction = 0; direction < 2; ++direction)
	{
		CHECK(line_intersects_circle(a, b, origin, 5.));
		CHECK(line_segment_intersects_circle(a, b, origin, 5.));
		auto contact = line_segment_circle_overlap_points(a, b, origin, 5.);
		CHECK(contact.size() == 1 && point_distance(contact.front(), {4., -3.}) < 1e-12);
		CHECK(!line_segment_intersects_circle(a, b, origin, 5. - 1e-10));
		CHECK(line_segment_circle_overlap_points(a, b, origin, 5. + 1e-10).size() == 2);
		std::swap(a, b);
	}
	CHECK(line_segment_circle_overlap_points({5, 0}, {6, 5}, origin, 5.).size() == 1);
	CHECK(line_segment_circle_overlap_points({6, 5}, {5, 0}, origin, 5.).size() == 1);
	auto overlap = line_segment_circle_overlap_points({4, 0}, origin, origin, 2.);
	CHECK(overlap.size() == 2 && overlap.front() == Vector2d(2, 0) && overlap.back() == origin);
	CHECK(!line_segment_intersects_circle(origin, {1, 0}, {2, 0}, .5));
	CHECK(line_intersects_circle(origin, {1, 0}, {2, 0}, .5));
}

void annulus_sampling()
{
	world_random.seed(2027);
	const Vector2d center{100, 200};
	CHECK(random_point_inside_circle(center, 0., 0.) == center);
	const auto combat = combat_random;
	int inner_half = 0, near_axes = 0;
	for (int i = 0; i < 10000; ++i)
	{
		auto offset = random_point_inside_circle(center, 10., 2.) - center;
		auto squared = offset.get_squared_length();
		CHECK(squared >= 4 && squared <= 100);
		if (squared < 52) ++inner_half;
		if (std::abs(offset.x * offset.y) < squared * std::sqrt(.125)) ++near_axes;
	}
	CHECK(std::abs(inner_half - 5000) < 250 && std::abs(near_axes - 5000) < 250);
	CHECK(combat_random == combat);
}
