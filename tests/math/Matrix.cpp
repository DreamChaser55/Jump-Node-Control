#include "../../Matrix.h"
#include "suite.h"

void matrix_arithmetic()
{
	const auto identity = Matrix3x3d::identity();
	CHECK(Matrix3x3d{}.matrix == Matrix3x3d::zero().matrix);
	CHECK((2 - identity).matrix[0][0] == 1 && (2 - identity).matrix[0][1] == 2);
	CHECK((6 / (identity + 2)).matrix[0][0] == 2);
	try { (void)(2 / identity); CHECK(false); } catch (const std::domain_error&) {}
	try { (void)GetInverse(GetScalingMatrix({0, 1})); CHECK(false); } catch (const std::domain_error&) {}
	const auto transform = GetTranslationMatrix({10, 20}) * rotation_2d_rad(PI / 2) * GetScalingMatrix({2, 3});
	const Vector2d p{4, 6};
	CHECK(point_distance(transform_point(transform_point(p, transform), GetInverse(transform)), p) < 1e-10);
}
