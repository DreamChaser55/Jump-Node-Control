#pragma once

#include <stdexcept>

#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(#condition); } while (false)

void vector_defaults();
void vector_angles();
void segment_geometry();
void annulus_sampling();
void matrix_arithmetic();
void rectangle_intersection();
void rectangle_bounds();
void average_timer();
void random_choice();
void route_planning();
void jump_planning();

inline void run_math_tests()
{
	vector_defaults();
	vector_angles();
	segment_geometry();
	annulus_sampling();
	matrix_arithmetic();
	rectangle_intersection();
	rectangle_bounds();
	average_timer();
	random_choice();
	route_planning();
	jump_planning();
}
