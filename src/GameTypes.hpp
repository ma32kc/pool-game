#pragma once

#include <PxPhysicsAPI.h>

struct BallEntity {
    int id = -1;
    bool isCueBall = false;
    bool pocketed = false;
    physx::PxRigidDynamic* body = nullptr;
    physx::PxVec3 color {1.0f, 1.0f, 1.0f};
};

enum class GameState {
    Aim,
    PowerSelect,
    ShotInProgress,
    Win,
    Lose
};

enum class ActorKind {
    Ball,
    Pocket
};

struct ActorTag {
    ActorKind kind;
    void* payload;
};
