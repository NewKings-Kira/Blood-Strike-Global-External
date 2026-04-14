#pragma once
#include <cstdint>
using uptr = uintptr_t;

namespace offsets {
    // Module-level RVAs (addresses inside target module)
    inline constexpr uptr client_engine = 0x65F7AD0u;
    inline constexpr uptr actor_system  = 0x6BE1520u;

    // Member/field offsets (relative to the object pointer)
    // NOTE: updated client_engine_gameplay from 0x58 -> 0x30 based on runtime discovery
    inline constexpr uptr client_engine_gameplay              = 0x30; 
    inline constexpr uptr actor_list_head                     = 0x8;
    inline constexpr uptr next_node                          = 0x0;
    inline constexpr uptr node_actor                         = 0x18;
    inline constexpr uptr actor_entity                       = 0x40;
    inline constexpr uptr actor_identifier_data              = 0x2C0;
    inline constexpr uptr actor_identifier_value             = 0xC;
    inline constexpr uptr entity_actor_flag                  = 0x128;
    inline constexpr uptr entity_component_table             = 0x40;
    inline constexpr uptr entity_char_ctrl_index             = 0xA7;
    inline constexpr uptr entity_transform                   = 0x58;
    inline constexpr uptr entity_transform_update_component  = 0x118;
    inline constexpr uptr transform_translation              = 0x24;
    inline constexpr uptr gameplay_player                    = 0x58;
    inline constexpr uptr client_player_camera               = 0x238;
    inline constexpr uptr client_player_principle_role       = 0x288;
    inline constexpr uptr camera_origin                      = 0x7C;
    inline constexpr uptr camera_screen_width                = 0x2F0;
    inline constexpr uptr camera_screen_height               = 0x2F2;
    inline constexpr uptr camera_disabled                    = 0x300;
    inline constexpr uptr camera_view_matrix                 = 0x304;
    inline constexpr uptr camera_field_of_view               = 0x338;
    inline constexpr uptr actor_component_actor              = 0xD0;
    inline constexpr uptr actor_pose                         = 0x18;
    inline constexpr uptr pose_biped                         = 0x90;
    inline constexpr uptr bone_matrix                        = 0x30;
}