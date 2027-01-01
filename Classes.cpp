#include "Classes.h"

namespace Context_Menu
{
	bool open = false;
	Vector2f screen_px_position{0, 0};
	Vector2d world_position{0, 0};
	optional<EntityHandle> entity_clicked_on;
}

Selection selection;
unordered_map<string, EntityTemplate> entityTemplateMap;

string get_order_type_string(Order_Type type)
{
	switch (type)
	{
	case Order_Type::move: return "move";
	case Order_Type::move_sublight: return "move_sublight";
	case Order_Type::jump_intrasystem: return "jump_intrasystem";
	case Order_Type::jump_intersystem: return "jump_intersystem";
	case Order_Type::construct: return "construct";
	case Order_Type::colonize: return "colonize";
	case Order_Type::attack: return "attack";
	}
	return "Unknown";
}

string get_order_state_string(const Order_Status state)
{
	switch (state)
	{
		case Order_Status::Pending: return "Pending";
		case Order_Status::In_Progress: return "In Progress";
		case Order_Status::Finished: return "Finished";
		case Order_Status::Failed: return "Failed";
	}
	return "Unknown";
}
