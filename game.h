#pragma once
#include "mem.h"
#include "offsets.h"
#include <vector>
#include <string>

struct Vec3 {
    float x, y, z;
    Vec3() : x(0), y(0), z(0) {}
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    float Dot(const Vec3& v) const { return x * v.x + y * v.y + z * v.z; }
    float Length() const { return sqrtf(Dot(*this)); }
    Vec3 operator-(const Vec3& v) const { return Vec3(x - v.x, y - v.y, z - v.z); }
    Vec3 operator+(const Vec3& v) const { return Vec3(x + v.x, y + v.y, z + v.z); }
};

struct Matrix4x4 {
    float m[4][4];
};

class Game {
public:
    bool Setup(Memory& mem);
    void UpdateCamera();
    Vec3 WorldToScreen(const Vec3& world) const;

    uintptr_t GetLocalPawn() const;
    std::vector<uintptr_t> GetEntityList();
    bool IsValidTarget(uintptr_t entity) const;
    Vec3 GetEntityPosition(uintptr_t entity) const;
    Vec3 GetBoneWorldPos(uintptr_t entity, int boneId) const;
    float GetDistance(const Vec3& a, const Vec3& b) const;
    std::string GetPlayerName(uintptr_t entity) const;

    Memory* mem = nullptr;
    uintptr_t clientEngine = 0, gameplayPlayer = 0, camera = 0, localPawn = 0;
    Matrix4x4 viewMatrix = {}; // zero-initialize
    float fov = 90.0f;
    int screenW = 1920, screenH = 1080;
    Vec3 cameraOrigin;

    // Runtime-discovered offset for actor list head (falls back to offsets::actor_list_head)
    uintptr_t actorListHeadOffset = offsets::actor_list_head;
};