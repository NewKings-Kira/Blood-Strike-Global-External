#define _USE_MATH_DEFINES
#include "game.h"
#include "offsets.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

static bool IsPlausiblePointer(uintptr_t p, const Memory& mem) {
    if (p == 0) return false;
    if (p < 0x10000) return false;
    uintptr_t base = mem.Base();
    // Prefer pointers close to module base, but accept any reasonable user-space pointer
    if (p >= base - 0x2000000 && p <= base + 0x2000000) return true;
    if (p < 0x00007FFFFFFFFFFFULL) return true;
    return false;
}

// Scan actor system object for a field that looks like the actor list head.
// Validation strategy:
//  - read candidate = mem.Read<uintptr_t>(actorSys + off)
//  - check candidate is plausible
//  - check node = mem.Read<uintptr_t>(candidate) or mem.Read<uintptr_t>(candidate + some small step) yields a node
//  - check mem.Read<uintptr_t>(node + offsets::node_actor) yields actor pointer
//  - check mem.Read<uintptr_t>(actor + offsets::actor_entity) yields an entity pointer
static uintptr_t FindActorListHead(const Memory& mem, uintptr_t actorSys) {
    if (!actorSys) return 0;
    const size_t scanSize = 0x800; // scan first 2KB of actorSys
    const size_t step = sizeof(uintptr_t);
    for (size_t off = 0; off < scanSize; off += step) {
        uintptr_t probeAddr = actorSys + off;
        uintptr_t head = mem.Read<uintptr_t>(probeAddr);
        if (!IsPlausiblePointer(head, mem)) continue;

        // head may be pointer to a node or directly to a list structure.
        // try reading a node pointer from head (assume head points to node)
        uintptr_t firstNode = mem.Read<uintptr_t>(head);
        if (!IsPlausiblePointer(firstNode, mem)) {
            // also try head + 8 (some lists store pointer after tag)
            firstNode = mem.Read<uintptr_t>(head + 8);
        }
        if (!IsPlausiblePointer(firstNode, mem)) {
            // try treating head as the node (not a wrapper)
            firstNode = head;
        }

        // read actor from node using known node_actor offset
        uintptr_t actor = mem.Read<uintptr_t>(firstNode + offsets::node_actor);
        if (!IsPlausiblePointer(actor, mem)) continue;

        // read entity from actor using known actor_entity offset
        uintptr_t entity = mem.Read<uintptr_t>(actor + offsets::actor_entity);
        if (!IsPlausiblePointer(entity, mem)) continue;

        // Basic sanity: entity should not be equal to actor/sys/base
        if (entity == 0 || entity == actor || entity == actorSys) continue;

        // Looks valid: return the offset (relative to actorSys)
        return (uintptr_t)off;
    }
    return 0;
}

static void DumpOffsetsLog(const Memory& mem) {
    std::ofstream ofs("offsets_debug.txt", std::ios::out | std::ios::trunc);
    if (!ofs.is_open()) return;

    auto writeHex = [&](uintptr_t v) {
        std::ostringstream ss;
        ss << "0x" << std::hex << std::uppercase << v;
        return ss.str();
    };

    ofs << "Offsets debug log\n";
    ofs << "=================\n";
    ofs << "Remote process base: " << writeHex(mem.Base()) << "\n\n";

    // client_engine (module-level RVA)
    uintptr_t addr_client_engine = mem.Base() + offsets::client_engine;
    uintptr_t val_client_engine = mem.Read<uintptr_t>(addr_client_engine);
    ofs << "client_engine: addr=" << writeHex(addr_client_engine) << " -> " << writeHex(val_client_engine) << "\n";

    // gameplay attempt
    if (val_client_engine) {
        uintptr_t addr_gameplay = val_client_engine + offsets::client_engine_gameplay;
        uintptr_t val_gameplay = mem.Read<uintptr_t>(addr_gameplay);
        ofs << "client_engine->gameplay: addr=" << writeHex(addr_gameplay) << " -> " << writeHex(val_gameplay) << "\n";
    }

    // actor_system
    uintptr_t addr_actor_system = mem.Base() + offsets::actor_system;
    uintptr_t val_actor_system = mem.Read<uintptr_t>(addr_actor_system);
    ofs << "\nactor_system: addr=" << writeHex(addr_actor_system) << " -> " << writeHex(val_actor_system) << "\n";

    if (val_actor_system) {
        uintptr_t configured_head_addr = val_actor_system + offsets::actor_list_head;
        uintptr_t configured_head = mem.Read<uintptr_t>(configured_head_addr);
        ofs << "  configured actor_list_head: addr=" << writeHex(configured_head_addr) << " -> " << writeHex(configured_head) << "\n";

        // scan for a better head if configured looks invalid
        uintptr_t discoveredOffset = FindActorListHead(mem, val_actor_system);
        if (discoveredOffset) {
            uintptr_t discoveredAddr = val_actor_system + discoveredOffset;
            uintptr_t discoveredHead = mem.Read<uintptr_t>(discoveredAddr);
            ofs << "  discovered actor_list_head offset: 0x" << std::hex << discoveredOffset
                << " addr=" << writeHex(discoveredAddr) << " -> " << writeHex(discoveredHead) << "\n";
        } else {
            ofs << "  no actor_list_head discovered via scan\n";
        }
    }

    ofs << "\nCamera field RVAs (relative to camera pointer):\n";
    ofs << "  camera_origin RVA:  0x" << std::hex << offsets::camera_origin << "\n";
    ofs << "  view_matrix RVA:    0x" << std::hex << offsets::camera_view_matrix << "\n";
    ofs << "  screen_width RVA:   0x" << std::hex << offsets::camera_screen_width << "\n";
    ofs << "  screen_height RVA:  0x" << std::hex << offsets::camera_screen_height << "\n";
    ofs << "  field_of_view RVA:  0x" << std::hex << offsets::camera_field_of_view << "\n";

    ofs.close();
}

bool Game::Setup(Memory& mem) {
    this->mem = &mem;

    // Dump a debug log of the base+RVA reads to help identify which RVA is stale.
    DumpOffsetsLog(mem);

    auto fail = [](const char* step, uintptr_t addr) -> bool {
        char buf[256];
        sprintf_s(buf, "Offsets invalid: %s read returned 0.\nAddress: 0x%llx", step, (unsigned long long)addr);
        MessageBoxA(nullptr, buf, "Offsets invalid", MB_ICONERROR);
        return false;
    };

    // Read client engine (module base + RVA)
    uintptr_t clientEngineAddr = mem.Read<uintptr_t>(mem.Base() + offsets::client_engine);
    if (!clientEngineAddr) return fail("client_engine", mem.Base() + offsets::client_engine);
    clientEngine = clientEngineAddr;

    // Read gameplay pointer from clientEngine + client_engine_gameplay (member offset)
    uintptr_t gameplayAddr = mem.Read<uintptr_t>(clientEngine + offsets::client_engine_gameplay);
    if (!gameplayAddr) return fail("client_engine->gameplay", clientEngine + offsets::client_engine_gameplay);

    // Read gameplay player pointer
    uintptr_t gameplayPlayerAddr = mem.Read<uintptr_t>(gameplayAddr + offsets::gameplay_player);
    if (!gameplayPlayerAddr) return fail("gameplay->gameplay_player", gameplayAddr + offsets::gameplay_player);
    gameplayPlayer = gameplayPlayerAddr;

    // camera pointer
    uintptr_t cameraAddr = mem.Read<uintptr_t>(gameplayPlayer + offsets::client_player_camera);
    if (!cameraAddr) return fail("gameplay_player->client_player_camera", gameplayPlayer + offsets::client_player_camera);
    camera = cameraAddr;

    // local pawn pointer
    uintptr_t localPawnAddr = mem.Read<uintptr_t>(gameplayPlayer + offsets::client_player_principle_role);
    if (!localPawnAddr) {
        // local pawn might be zero if not in-game, but still report address for troubleshooting
        return fail("gameplay_player->client_player_principle_role (local pawn)", gameplayPlayer + offsets::client_player_principle_role);
    }
    localPawn = localPawnAddr;

    // actor_system: try to validate configured head, otherwise discover it
    uintptr_t actorSys = mem.Read<uintptr_t>(mem.Base() + offsets::actor_system);
    if (!actorSys) return fail("actor_system", mem.Base() + offsets::actor_system);

    uintptr_t configuredHead = mem.Read<uintptr_t>(actorSys + offsets::actor_list_head);
    bool configuredValid = false;
    if (IsPlausiblePointer(configuredHead, mem)) {
        uintptr_t node = mem.Read<uintptr_t>(configuredHead);
        if (IsPlausiblePointer(node, mem)) {
            uintptr_t actor = mem.Read<uintptr_t>(node + offsets::node_actor);
            if (IsPlausiblePointer(actor, mem)) {
                uintptr_t ent = mem.Read<uintptr_t>(actor + offsets::actor_entity);
                if (IsPlausiblePointer(ent, mem)) configuredValid = true;
            }
        }
    }

    if (configuredValid) {
        actorListHeadOffset = offsets::actor_list_head;
    } else {
        uintptr_t discoveredOffset = FindActorListHead(mem, actorSys);
        if (discoveredOffset) {
            actorListHeadOffset = discoveredOffset;
        } else {
            // if we can't discover, still continue but reads may fail later
            actorListHeadOffset = offsets::actor_list_head;
        }
    }

    // prime camera data
    UpdateCamera();
    return true;
}

void Game::UpdateCamera() {
    if (!camera) return;
    cameraOrigin = mem->Read<Vec3>(camera + offsets::camera_origin);
    viewMatrix = mem->Read<Matrix4x4>(camera + offsets::camera_view_matrix);
    screenW = mem->Read<int>(camera + offsets::camera_screen_width);
    screenH = mem->Read<int>(camera + offsets::camera_screen_height);
    fov = mem->Read<float>(camera + offsets::camera_field_of_view);
}

Vec3 Game::WorldToScreen(const Vec3& world) const {
    float x = world.x * viewMatrix.m[0][0] + world.y * viewMatrix.m[1][0] + world.z * viewMatrix.m[2][0] + viewMatrix.m[3][0];
    float y = world.x * viewMatrix.m[0][1] + world.y * viewMatrix.m[1][1] + world.z * viewMatrix.m[2][1] + viewMatrix.m[3][1];
    float z = world.x * viewMatrix.m[0][2] + world.y * viewMatrix.m[1][2] + world.z * viewMatrix.m[2][2] + viewMatrix.m[3][2];
    float w = world.x * viewMatrix.m[0][3] + world.y * viewMatrix.m[1][3] + world.z * viewMatrix.m[2][3] + viewMatrix.m[3][3];

    if (w < 0.001f) return Vec3(0, 0, 0);
    float invW = 1.0f / w;
    float sx = (x * invW + 1.0f) * 0.5f * screenW;
    float sy = (1.0f - (y * invW)) * 0.5f * screenH;
    return Vec3(sx, sy, z * invW);
}

uintptr_t Game::GetLocalPawn() const { return localPawn; }

std::vector<uintptr_t> Game::GetEntityList() {
    std::vector<uintptr_t> ents;
    uintptr_t actorSys = mem->Read<uintptr_t>(offsets::actor_system + mem->Base());
    if (!actorSys) return ents;
    uintptr_t head = mem->Read<uintptr_t>(actorSys + actorListHeadOffset);
    uintptr_t node = head;
    // If head appears to be a wrapper (not a node), try dereferencing once.
    if (node && !IsPlausiblePointer(mem->Read<uintptr_t>(node + offsets::node_actor), *mem)) {
        uintptr_t maybe = mem->Read<uintptr_t>(node);
        if (IsPlausiblePointer(maybe, *mem)) node = maybe;
    }
    while (node) {
        uintptr_t actor = mem->Read<uintptr_t>(node + offsets::node_actor);
        if (actor) {
            uintptr_t entity = mem->Read<uintptr_t>(actor + offsets::actor_entity);
            if (entity && (mem->Read<uint8_t>(entity + offsets::entity_actor_flag) & 1))
                ents.push_back(entity);
        }
        node = mem->Read<uintptr_t>(node + offsets::next_node);
    }
    return ents;
}

bool Game::IsValidTarget(uintptr_t entity) const {
    if (!entity || entity == localPawn) return false;
    uintptr_t idData = mem->Read<uintptr_t>(entity + offsets::actor_identifier_data);
    if (idData && localPawn) {
        int team = mem->Read<int>(idData + offsets::actor_identifier_value);
        uintptr_t localId = mem->Read<uintptr_t>(localPawn + offsets::actor_identifier_data);
        int localTeam = localId ? mem->Read<int>(localId + offsets::actor_identifier_value) : -1;
        if (team == localTeam) return false;
    }
    return true;
}

Vec3 Game::GetEntityPosition(uintptr_t entity) const {
    uintptr_t compTable = mem->Read<uintptr_t>(entity + offsets::entity_component_table);
    if (!compTable) return Vec3();
    uintptr_t charCtrl = mem->Read<uintptr_t>(compTable + offsets::entity_char_ctrl_index * 8);
    if (!charCtrl) return Vec3();
    uintptr_t transform = mem->Read<uintptr_t>(charCtrl + offsets::entity_transform);
    if (!transform) return Vec3();
    uintptr_t updateComp = mem->Read<uintptr_t>(transform + offsets::entity_transform_update_component);
    if (!updateComp) return Vec3();
    return mem->Read<Vec3>(updateComp + offsets::transform_translation);
}

Vec3 Game::GetBoneWorldPos(uintptr_t entity, int boneId) const {
    uintptr_t compTable = mem->Read<uintptr_t>(entity + offsets::entity_component_table);
    if (!compTable) return Vec3();
    uintptr_t charCtrl = mem->Read<uintptr_t>(compTable + offsets::entity_char_ctrl_index * 8);
    if (!charCtrl) return Vec3();
    uintptr_t pose = mem->Read<uintptr_t>(charCtrl + offsets::actor_pose);
    if (!pose) return Vec3();
    uintptr_t biped = mem->Read<uintptr_t>(pose + offsets::pose_biped);
    if (!biped) return Vec3();
    uintptr_t boneMatrices = mem->Read<uintptr_t>(biped + offsets::bone_matrix);
    if (!boneMatrices) return Vec3();
    Matrix4x4 mat = mem->Read<Matrix4x4>(boneMatrices + boneId * 64);
    Vec3 bonePos(mat.m[3][0], mat.m[3][1], mat.m[3][2]);
    Vec3 entPos = GetEntityPosition(entity);
    bonePos.x += entPos.x;
    bonePos.y += entPos.y;
    bonePos.z += entPos.z;
    return bonePos;
}

float Game::GetDistance(const Vec3& a, const Vec3& b) const {
    Vec3 d = a - b;
    return d.Length();
}

std::string Game::GetPlayerName(uintptr_t entity) const {
    uintptr_t idData = mem->Read<uintptr_t>(entity + offsets::actor_identifier_data);
    if (idData) return mem->ReadString(idData + 0x10, 32);
    return "Unknown";
}