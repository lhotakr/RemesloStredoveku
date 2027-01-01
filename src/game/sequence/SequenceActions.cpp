#include "SequenceActions.h"
#include "SequenceDefinition.h"

#include <algorithm>

namespace sequence
{
    const std::vector<ActionTypeInfo>& AllActionTypes()
    {
        static const std::vector<ActionTypeInfo> kTypes = {
            {"Flow", "wait"},
            {"Flow", "parallel"},
            {"Flow", "goto"},
            {"Flow", "end_sequence"},
            {"Flow", "set_flag"},
            {"Flow", "require_flag"},
            {"Screen", "fade_in"},
            {"Screen", "fade_out"},
            {"Screen", "screen_flash"},
            {"Screen", "show_text"},
            {"Screen", "hide_text"},
            {"Camera", "set_camera"},
            {"Camera", "camera_move"},
            {"Camera", "camera_follow"},
            {"Camera", "camera_shake"},
            {"Actor", "spawn_actor"},
            {"Actor", "remove_actor"},
            {"Actor", "move_actor"},
            {"Actor", "set_actor_animation"},
            {"Actor", "face_actor"},
            {"Audio", "play_music"},
            {"Audio", "stop_music"},
            {"Audio", "set_music_volume"},
            {"Audio", "set_sfx_volume"},
            {"Audio", "duck_music"},
            {"Audio", "restore_music"},
            {"Audio", "play_sfx"},
            {"Audio", "play_voice"},
            {"World", "set_time"},
            {"World", "set_weather"},
            {"World", "load_map"},
            {"World", "load_scene"},
            {"Game", "teleport_player"},
            {"Game", "wait_for_player"},
            {"Game", "enable_player_control"},
            {"Game", "disable_player_control"},
            {"Game", "start_dialog"},
            {"Game", "pickup_item"},
            {"Game", "change_renderer_mode"},
            {"Actor", "show_prop"},
            {"Actor", "hide_prop"},
            {"Actor", "show_actor"},
            {"Actor", "hide_actor"},
        };
        return kTypes;
    }

    std::string ActionDisplayName(const ActionDef& action, bool showId)
    {
        std::string type = action.type.empty() ? "<missing>" : action.type;
        const auto label = action.data.find("label");
        if (label != action.data.end() && label->is_string() && !label->get_ref<const std::string&>().empty())
        {
            std::replace(type.begin(), type.end(), '_', ' ');
            return type + ": " + label->get_ref<const std::string&>();
        }
        const auto id = action.data.find("id");
        if (showId && id != action.data.end() && id->is_string())
            return type + " " + id->get_ref<const std::string&>();
        return type;
    }

    bool IsKnownActionType(const std::string& type)
    {
        const auto& types = AllActionTypes();
        return std::any_of(types.begin(), types.end(), [&](const ActionTypeInfo& info)
        {
            return type == info.type;
        });
    }
}
