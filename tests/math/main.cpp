#include "suite.h"
#include <iostream>

int main() try
{
	run_math_tests();
	std::cout << "Math tests passed\n";
}
catch (const std::exception& error)
{
	std::cerr << "Math test failed: " << error.what() << '\n';
	return 1;
}
