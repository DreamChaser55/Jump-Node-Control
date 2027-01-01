#include "../../Utilities.h"
#include "suite.h"

void average_timer()
{
	Moving_average_timer timer;
	CHECK(timer.get_moving_average() == nanoseconds::zero());
	timer.buffer = {nanoseconds{10}, nanoseconds{20}};
	CHECK(timer.get_moving_average() == nanoseconds{15});
	for (int i = 0; i < 110; ++i) timer.end();
	CHECK(timer.buffer.size() == 100);
}

void random_choice()
{
	std::minstd_rand rng{10};
	const auto initial = rng;
	vector<int> choices;
	CHECK(choose(rng, choices) == nullptr && initial == rng);
	choices.push_back(4);
	CHECK(choose(rng, choices) == &choices.front());
}
