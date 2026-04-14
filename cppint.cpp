// Simple offsets extractor that parses SDK.hpp for obvious module-level RVAs
// Usage:
// 1) Add this file to your project as a small console tool (Platform x64).
// 2) Ensure the project include path contains the folder with SDK.hpp, or adjust the include below.
// 3) Build and run: it writes "offsets_generated.h" next to the exe.
// NOTE: This only extracts a few patterns automatically (e.g. GetClientEngine); you should verify values
// and fill any remaining member offsets manually (or expand the extractor).

#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <iterator>
#include <string>
#include <unordered_map>

int main(int argc, char** argv) {
    // Try to find SDK.hpp in a few common relative locations if not supplied.
    const char* sdkPaths[] = {
        "SDK.hpp",
        "..\\..\\Downloads\\SDK.hpp",
        "..\\SDK.hpp"
    };

    std::string sdkText;
    for (auto p : sdkPaths) {
        std::ifstream ifs(p);
        if (ifs) {
            sdkText.assign((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            std::cout << "Loaded SDK from: " << p << "\n";
            break;
        }
    }
    if (sdkText.empty()) {
        std::cerr << "SDK.hpp not found. Run this tool from the repository root or pass SDK.hpp path (not implemented CLI).\n";
        return 2;
    }

    auto find_rva_in_getter = [&](const std::string& fnName) -> unsigned long long {
        // match patterns like: GetBase()+0x65F7AD0u or GetBase() + 0x65F7AD0u
        std::regex re(fnName + R"(\s*\(\)\s*\{[^}]*GetBase\(\)\s*\+\s*0x([0-9A-Fa-f]+)u)", std::regex::icase);
        std::smatch m;
        if (std::regex_search(sdkText, m, re) && m.size() >= 2) {
            unsigned long long v = 0;
            std::stringstream ss;
            ss << std::hex << m[1].str();
            ss >> v;
            return v;
        }
        return 0;
    };

    // Patterns to search. Add more names if SDK.hpp provides other helpers (e.g. GetActorSystem).
    std::unordered_map<std::string, unsigned long long> found;
    found["client_engine_rva"] = find_rva_in_getter("GetClientEngine");
    // Try searching for other getter functions by name if available in SDK.hpp.
    // found["iworld_rva"] = find_rva_in_getter("GetIWorld");
    // found["igameplay_rva"] = find_rva_in_getter("GetIGameplay"); // if present

    // fallback: try to search for explicit hex constant occurrences with recognizable names
    auto find_const = [&](const std::string& token) -> unsigned long long {
        // match patterns like: token = 0x65F7AD0u or token( = 0x... )
        std::regex re(token + R"(\s*=\s*0x([0-9A-Fa-f]+)u)");
        std::smatch m;
        if (std::regex_search(sdkText, m, re) && m.size() >= 2) {
            unsigned long long v = 0;
            std::stringstream ss;
            ss << std::hex << m[1].str();
            ss >> v;
            return v;
        }
        return 0;
    };

    // write offsets_generated.h
    std::ofstream ofs("offsets_generated.h", std::ios::trunc);
    ofs << "#pragma once\n#include <cstdint>\nusing uptr = uintptr_t;\n\nnamespace offsets {\n";
    if (found["client_engine_rva"]) {
        ofs << "    // extracted from SDK.hpp (GetClientEngine)\n";
        ofs << "    inline constexpr uptr client_engine = 0x" << std::hex << found["client_engine_rva"] << "u;\n";
    }
    else {
        ofs << "    // client_engine NOT FOUND automatically; please fill manually\n";
        ofs << "    inline constexpr uptr client_engine = 0x65F7AD0u; // example fallback\n";
    }

    // actor_system is often provided as a global/global RVA; try to grep for a known symbol name
    unsigned long long actorSys = 0;
    // try a few tokens that might exist in SDK.hpp
    actorSys = find_const("actor_system");
    if (!actorSys) actorSys = find_const("ActorSystem");
    if (!actorSys) actorSys = 0; // leave zero if not found

    if (actorSys) {
        ofs << "    inline constexpr uptr actor_system  = 0x" << std::hex << actorSys << "u;\n";
    }
    else {
        ofs << "    // actor_system NOT FOUND automatically; please fill manually\n";
        ofs << "    inline constexpr uptr actor_system  = 0x6BE1520u; // example fallback\n";
    }

    ofs << "\n    // Member/field offsets (relative to the object pointer)\n";
    ofs << "    // The tool cannot reliably extract member offsets for arbitrary structs automatically.\n";
    ofs << "    // Verify and replace the values below with the correct member offsets from your SDK.\n";
    ofs << "    inline constexpr uptr client_engine_gameplay              = 0x30; // update if needed\n";
    ofs << "    inline constexpr uptr actor_list_head                     = 0x8;  // update if needed\n";
    ofs << "    inline constexpr uptr next_node                          = 0x0;\n";
    ofs << "    inline constexpr uptr node_actor                         = 0x18;\n";
    ofs << "    inline constexpr uptr actor_entity                       = 0x40;\n";
    ofs << "    inline constexpr uptr actor_identifier_data              = 0x2C0;\n";
    ofs << "    inline constexpr uptr actor_identifier_value             = 0xC;\n";
    ofs << "    inline constexpr uptr entity_actor_flag                  = 0x128;\n";
    ofs << "    inline constexpr uptr entity_component_table             = 0x40;\n";
    ofs << "    inline constexpr uptr entity_char_ctrl_index             = 0xA7;\n";
    ofs << "    inline constexpr uptr entity_transform                   = 0x58;\n";
    ofs << "    inline constexpr uptr entity_transform_update_component  = 0x118;\n";
    ofs << "    inline constexpr uptr transform_translation              = 0x24;\n";
    ofs << "    inline constexpr uptr gameplay_player                    = 0x58;\n";
    ofs << "    inline constexpr uptr client_player_camera               = 0x238;\n";
    ofs << "    inline constexpr uptr client_player_principle_role       = 0x288;\n";
    ofs << "    inline constexpr uptr camera_origin                      = 0x7C;\n";
    ofs << "    inline constexpr uptr camera_screen_width                = 0x2F0;\n";
    ofs << "    inline constexpr uptr camera_screen_height               = 0x2F2;\n";
    ofs << "    inline constexpr uptr camera_disabled                    = 0x300;\n";
    ofs << "    inline constexpr uptr camera_view_matrix                 = 0x304;\n";
    ofs << "    inline constexpr uptr camera_field_of_view               = 0x338;\n";
    ofs << "    inline constexpr uptr actor_component_actor              = 0xD0;\n";
    ofs << "    inline constexpr uptr actor_pose                         = 0x18;\n";
    ofs << "    inline constexpr uptr pose_biped                         = 0x90;\n";
    ofs << "    inline constexpr uptr bone_matrix                        = 0x30;\n";
    ofs << "}\n";
    ofs.close();

    std::cout << "Wrote offsets_generated.h — inspect and copy values into your project's offsets.h or replace it.\n";
    return 0;
}
