#pragma once

#include <array>
#include <cmath>
#include <stdexcept>
#include "Vector2.h"

// double precision 3x3 matrix
class Matrix3x3d final
{
public:
	std::array<std::array<double, 3>, 3> matrix{};

	constexpr Matrix3x3d() = default;
	static constexpr Matrix3x3d zero() { return {}; }
	static constexpr Matrix3x3d identity()
	{
		Matrix3x3d result{};
		for (int i = 0; i < 3; ++i) result.matrix[i][i] = 1.;
		return result;
	}

	Matrix3x3d(const std::array<int, 9> array_arg)
	{
		int k = 0;
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] = array_arg[k];
				++k;
			}
		}
	}

	// matrix - matrix operators

	Matrix3x3d& operator+=(const Matrix3x3d& rhs)
	{
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] += rhs.matrix[i][j];
			}
		}
		return *this;
	}
	friend Matrix3x3d operator+(Matrix3x3d lhs, const Matrix3x3d& rhs)
	{
		return lhs += rhs;
	}

	Matrix3x3d& operator-=(const Matrix3x3d& rhs)
	{
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] -= rhs.matrix[i][j];
			}
		}
		return *this;
	}
	friend Matrix3x3d operator-(Matrix3x3d lhs, const Matrix3x3d& rhs)
	{
		return lhs -= rhs;
	}

	Matrix3x3d& operator*=(const Matrix3x3d& rhs)
	{
		auto Result = Matrix3x3d::zero();

		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				for (int k = 0; k < 3; ++k)
				{
					Result.matrix[i][j] += matrix[i][k] * rhs.matrix[k][j];
				}
			}
		}

		*this = Result;
		return *this;
	}
	friend Matrix3x3d operator*(Matrix3x3d lhs, const Matrix3x3d& rhs)
	{
		return lhs *= rhs;
	}

	// Division is element-wise. Validate the entire divisor before modifying any element.
	Matrix3x3d& operator/=(const Matrix3x3d& rhs)
	{
		for (const auto& row : rhs.matrix)
			for (double value : row)
				if (value == 0) throw std::domain_error("Division by a zero matrix entry");
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] /= rhs.matrix[i][j];
			}
		}
		return *this;
	}
	friend Matrix3x3d operator/(Matrix3x3d lhs, const Matrix3x3d& rhs)
	{
		return lhs /= rhs;
	}

	// matrix - scalar operations

	Matrix3x3d& operator+=(const double& rhs)
	{
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] += rhs;
			}
		}
		return *this;
	}
	friend Matrix3x3d operator+(Matrix3x3d lhs, const double& rhs)
	{
		return lhs += rhs;
	}
	friend Matrix3x3d operator+(const double& lhs, Matrix3x3d rhs)
	{
		return rhs += lhs;
	}

	Matrix3x3d& operator-=(const double& rhs)
	{
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] -= rhs;
			}
		}
		return *this;
	}
	friend Matrix3x3d operator-(Matrix3x3d lhs, const double& rhs)
	{
		return lhs -= rhs;
	}
	friend Matrix3x3d operator-(const double& lhs, Matrix3x3d rhs)
	{
		for (auto& row : rhs.matrix)
			for (auto& value : row) value = lhs - value;
		return rhs;
	}

	Matrix3x3d& operator*=(const double& rhs)
	{
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] *= rhs;
			}
		}
		return *this;
	}
	friend Matrix3x3d operator*(Matrix3x3d lhs, const double& rhs)
	{
		return lhs *= rhs;
	}
	friend Matrix3x3d operator*(const double& lhs, Matrix3x3d rhs)
	{
		return rhs *= lhs;
	}

	Matrix3x3d& operator/=(const double& rhs)
	{
		if (rhs == 0) throw std::domain_error("Matrix division by zero");
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				matrix[i][j] /= rhs;
			}
		}
		return *this;
	}
	friend Matrix3x3d operator/(Matrix3x3d lhs, const double& rhs)
	{
		return lhs /= rhs;
	}
	friend Matrix3x3d operator/(const double& lhs, Matrix3x3d rhs)
	{
		for (auto& row : rhs.matrix)
			for (auto& value : row)
			{
				if (value == 0) throw std::domain_error("Division by a zero matrix entry");
				value = lhs / value;
			}
		return rhs;
	}

	// Member functions

	void Print() const
	{
		for (int i = 0; i < 3; ++i)
		{
			for (int j = 0; j < 3; ++j)
			{
				std::cout << matrix[i][j] << "  ";
				if (j == 2)
				{
					std::cout << NEWL;
				}
			}
		}
		std::cout << NEWL;
	}
};

// matrix inverse, transpose, scaling, translation, rotation, vector transform:

inline Matrix3x3d GetInverse(const Matrix3x3d& matrix_param)
{
	const double det =	matrix_param.matrix[0][0] * (matrix_param.matrix[1][1] * matrix_param.matrix[2][2] - matrix_param.matrix[2][1] * matrix_param.matrix[1][2]) -
						matrix_param.matrix[0][1] * (matrix_param.matrix[1][0] * matrix_param.matrix[2][2] - matrix_param.matrix[1][2] * matrix_param.matrix[2][0]) +
						matrix_param.matrix[0][2] * (matrix_param.matrix[1][0] * matrix_param.matrix[2][1] - matrix_param.matrix[1][1] * matrix_param.matrix[2][0]);

	if (!std::isfinite(det) || det == 0)
		throw std::domain_error("Cannot invert a singular or nonfinite matrix");
	const double invdet = 1 / det;
	if (!std::isfinite(invdet)) throw std::domain_error("Matrix inverse exceeds numeric range");

	auto Result = Matrix3x3d::zero(); // inverse of matrix matrix_param
	Result.matrix[0][0] = (matrix_param.matrix[1][1] * matrix_param.matrix[2][2] - matrix_param.matrix[2][1] * matrix_param.matrix[1][2]) * invdet;
	Result.matrix[0][1] = (matrix_param.matrix[0][2] * matrix_param.matrix[2][1] - matrix_param.matrix[0][1] * matrix_param.matrix[2][2]) * invdet;
	Result.matrix[0][2] = (matrix_param.matrix[0][1] * matrix_param.matrix[1][2] - matrix_param.matrix[0][2] * matrix_param.matrix[1][1]) * invdet;
	Result.matrix[1][0] = (matrix_param.matrix[1][2] * matrix_param.matrix[2][0] - matrix_param.matrix[1][0] * matrix_param.matrix[2][2]) * invdet;
	Result.matrix[1][1] = (matrix_param.matrix[0][0] * matrix_param.matrix[2][2] - matrix_param.matrix[0][2] * matrix_param.matrix[2][0]) * invdet;
	Result.matrix[1][2] = (matrix_param.matrix[1][0] * matrix_param.matrix[0][2] - matrix_param.matrix[0][0] * matrix_param.matrix[1][2]) * invdet;
	Result.matrix[2][0] = (matrix_param.matrix[1][0] * matrix_param.matrix[2][1] - matrix_param.matrix[2][0] * matrix_param.matrix[1][1]) * invdet;
	Result.matrix[2][1] = (matrix_param.matrix[2][0] * matrix_param.matrix[0][1] - matrix_param.matrix[0][0] * matrix_param.matrix[2][1]) * invdet;
	Result.matrix[2][2] = (matrix_param.matrix[0][0] * matrix_param.matrix[1][1] - matrix_param.matrix[1][0] * matrix_param.matrix[0][1]) * invdet;

	return Result;
}

inline Matrix3x3d GetTranspose(const Matrix3x3d& matrix_param)
{
	auto Result = Matrix3x3d::zero();
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			Result.matrix[j][i] = matrix_param.matrix[i][j];
		}
	}
	return Result;
}

inline Matrix3x3d GetScalingMatrix(const Vector2d& sizes)
{
	auto Result = Matrix3x3d::identity();

	Result.matrix[0][0] = sizes.x;
	Result.matrix[1][1] = sizes.y;

	return Result;
}

inline Matrix3x3d GetTranslationMatrix(const Vector2d& offsets)
{
	auto Result = Matrix3x3d::identity();

	Result.matrix[0][2] = offsets.x;
	Result.matrix[1][2] = offsets.y;

	return Result;
}

inline Matrix3x3d rotation_2d_rad(const double angle_rad) // in radians
{
	auto Result = Matrix3x3d::identity();

	Result.matrix[0][0] = cos(angle_rad);
	Result.matrix[0][1] = -sin(angle_rad);
	Result.matrix[1][0] = sin(angle_rad);
	Result.matrix[1][1] = cos(angle_rad);

	return Result;
}

// A displacement has homogeneous coordinate zero, so translation does not apply.
inline Vector2d transform_displacement(Vector2d delta, const Matrix3x3d& matrix)
{
	const auto& m = matrix.matrix;
	return {m[0][0] * delta.x + m[0][1] * delta.y, m[1][0] * delta.x + m[1][1] * delta.y};
}

inline Vector2d transform_point(const Vector2d& vector, const Matrix3x3d& matrix)
{
	return Vector2d(matrix.matrix[0][0] * vector.x + matrix.matrix[0][1] * vector.y + matrix.matrix[0][2],
					matrix.matrix[1][0] * vector.x + matrix.matrix[1][1] * vector.y + matrix.matrix[1][2]);
}
