#include "../RuntimeFiles.h"
#include "../RuntimeFiles.h"
#include "../Engine.h"
#include "../Classes.h"
#include "../ECS.h"
#include "../ECS.h"
#include "../Functions.h"
#include "../Functions.h"
#include "math/suite.h"

void verify_shared_state(const Camera& view, const Selection& expected, Entity* ship)
{
	CHECK(&view == &camera && &expected == &selection);
	CHECK(selection.is_selected(ship));
	CHECK(Entity::live_entities_by_id.at(ship->id) == ship);
	CHECK(Systems.front() == ship->c_drawable_ptr->in_system_ptr);
	CHECK(Component::Spacecraft::Colony.size() == 1);
}
