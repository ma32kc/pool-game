#pragma once

#include "GameTypes.hpp"
#include "PhysicsWorld.hpp"

#include <GLFW/glfw3.h>

#include <memory>
#include <string>
#include <vector>

class BilliardsGame {
public:
    explicit BilliardsGame(GLFWwindow* window);
    ~BilliardsGame();

    void update(float dt);
    void render();
    void onKey(int key, int action);
    void reset();

private:
    struct PocketMarker {
        physx::PxVec3 position;
        float radius = 0.0f;
    };

    GLFWwindow* window_ = nullptr;
    PhysicsWorld physics_;
    std::vector<std::unique_ptr<BallEntity>> balls_;
    std::vector<physx::PxRigidActor*> staticActors_;
    std::vector<PocketMarker> pockets_;
    std::vector<std::unique_ptr<ActorTag>> actorTags_;

    GameState state_ = GameState::Aim;
    float aimAngle_ = 0.0f;
    float shotPower_ = 6.0f;
    float fixedTimeStep_ = 1.0f / 180.0f;
    float timeAccumulator_ = 0.0f;
    float cueAnimationTime_ = 0.0f;
    float cueRetreatDistance_ = 0.45f;
    float titleRefreshTimer_ = 0.0f;
    bool cueVisible_ = true;
    bool impulseApplied_ = false;
    bool resetRequested_ = false;

    physx::PxVec3 pendingImpulse_ {0.0f, 0.0f, 0.0f};
    std::string lastWindowTitle_;

    bool createScene();
    void destroyScene();
    void createTable();
    void createBalls();

    void handleContinuousInput(float dt);
    void updateCueAnimation(float dt);
    void processPocketedBalls();
    void updateGameState();
    void updateWindowTitle();

    bool allBallsStopped() const;
    bool canShoot() const;
    int remainingTargetBalls() const;

    physx::PxVec3 cueBallPosition() const;
    physx::PxVec3 shotDirection() const;
    float cueVisualOffset() const;

    BallEntity* cueBall();
    const BallEntity* cueBall() const;

    ActorTag* makeTag(ActorKind kind, void* payload);
    void releaseActor(physx::PxRigidActor*& actor);

    void drawTable() const;
    void drawPockets() const;
    void drawBalls() const;
    void drawCue() const;

    static void drawBox(const physx::PxVec3& center, const physx::PxVec3& halfExtents, const physx::PxVec3& color);
    static void drawSphere(const physx::PxVec3& center, float radius, const physx::PxVec3& color, int slices = 20, int stacks = 16);
    static void drawDisk(const physx::PxVec3& center, float radius, const physx::PxVec3& color, int segments = 32);
};
