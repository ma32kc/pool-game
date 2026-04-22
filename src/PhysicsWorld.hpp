#pragma once

#include "GameTypes.hpp"

#include <vector>

class PocketEventCallback final : public physx::PxSimulationEventCallback {
public:
    void onConstraintBreak(physx::PxConstraintInfo*, physx::PxU32) override {}
    void onWake(physx::PxActor**, physx::PxU32) override {}
    void onSleep(physx::PxActor**, physx::PxU32) override {}
    void onContact(const physx::PxContactPairHeader&, const physx::PxContactPair*, physx::PxU32) override {}
    void onAdvance(const physx::PxRigidBody* const*, const physx::PxTransform*, const physx::PxU32) override {}

    void onTrigger(physx::PxTriggerPair* pairs, physx::PxU32 count) override;
    std::vector<BallEntity*> consumePocketed();
    void clear();

private:
    std::vector<BallEntity*> pocketedBalls_;
};

class PhysicsWorld {
public:
    PhysicsWorld() = default;
    ~PhysicsWorld();

    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    bool init();
    void shutdown();
    void step(float dt);

    physx::PxPhysics* physics() const { return physics_; }
    physx::PxScene* scene() const { return scene_; }
    physx::PxMaterial* material() const { return material_; }
    PocketEventCallback& eventCallback() { return eventCallback_; }

private:
    physx::PxDefaultAllocator allocator_;
    physx::PxDefaultErrorCallback errorCallback_;
    physx::PxFoundation* foundation_ = nullptr;
    physx::PxPvd* pvd_ = nullptr;
    physx::PxPvdTransport* pvdTransport_ = nullptr;
    physx::PxPhysics* physics_ = nullptr;
    physx::PxDefaultCpuDispatcher* dispatcher_ = nullptr;
    physx::PxScene* scene_ = nullptr;
    physx::PxMaterial* material_ = nullptr;
    PocketEventCallback eventCallback_;
};
