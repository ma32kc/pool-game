#include "PhysicsWorld.hpp"

#include <PxPhysicsAPI.h>

#include <algorithm>

using namespace physx;

namespace {
constexpr float kGravity = -9.81f;
}

void PocketEventCallback::onTrigger(PxTriggerPair* pairs, PxU32 count) {
    for (PxU32 i = 0; i < count; ++i) {
        const PxTriggerPair& pair = pairs[i];
        if (!(pair.status & PxPairFlag::eNOTIFY_TOUCH_FOUND)) {
            continue;
        }

        if (!pair.triggerActor || !pair.otherActor) {
            continue;
        }

        auto* triggerTag = static_cast<ActorTag*>(pair.triggerActor->userData);
        auto* otherTag = static_cast<ActorTag*>(pair.otherActor->userData);
        if (!triggerTag || !otherTag) {
            continue;
        }

        if (triggerTag->kind != ActorKind::Pocket || otherTag->kind != ActorKind::Ball) {
            continue;
        }

        auto* ball = static_cast<BallEntity*>(otherTag->payload);
        if (!ball || ball->pocketed) {
            continue;
        }

        if (std::find(pocketedBalls_.begin(), pocketedBalls_.end(), ball) == pocketedBalls_.end()) {
            pocketedBalls_.push_back(ball);
        }
    }
}

std::vector<BallEntity*> PocketEventCallback::consumePocketed() {
    std::vector<BallEntity*> out = pocketedBalls_;
    pocketedBalls_.clear();
    return out;
}

void PocketEventCallback::clear() {
    pocketedBalls_.clear();
}

PhysicsWorld::~PhysicsWorld() {
    shutdown();
}

bool PhysicsWorld::init() {
    shutdown();

    foundation_ = PxCreateFoundation(PX_PHYSICS_VERSION, allocator_, errorCallback_);
    if (!foundation_) {
        return false;
    }

#if defined(PH_LABS_ENABLE_PVD)
    pvd_ = PxCreatePvd(*foundation_);
    if (pvd_) {
        pvdTransport_ = PxDefaultPvdSocketTransportCreate("127.0.0.1", 5425, 10);
        if (pvdTransport_) {
            pvd_->connect(*pvdTransport_, PxPvdInstrumentationFlag::eALL);
        }
    }
#endif

    PxTolerancesScale scale;
    physics_ = PxCreatePhysics(PX_PHYSICS_VERSION, *foundation_, scale, true, pvd_);
    if (!physics_) {
        shutdown();
        return false;
    }

    PxSceneDesc sceneDesc(physics_->getTolerancesScale());
    sceneDesc.gravity = PxVec3(0.0f, kGravity, 0.0f);
    dispatcher_ = PxDefaultCpuDispatcherCreate(2);
    sceneDesc.cpuDispatcher = dispatcher_;
    sceneDesc.filterShader = PxDefaultSimulationFilterShader;
    sceneDesc.simulationEventCallback = &eventCallback_;
    sceneDesc.flags |= PxSceneFlag::eENABLE_PCM;
    sceneDesc.flags |= PxSceneFlag::eENABLE_CCD;
    sceneDesc.bounceThresholdVelocity = 0.2f;
    scene_ = physics_->createScene(sceneDesc);
    if (!scene_) {
        shutdown();
        return false;
    }

    material_ = physics_->createMaterial(0.85f, 0.80f, 0.78f);
    if (!material_) {
        shutdown();
        return false;
    }

    return true;
}

void PhysicsWorld::shutdown() {
    if (scene_) {
        scene_->release();
        scene_ = nullptr;
    }
    if (dispatcher_) {
        dispatcher_->release();
        dispatcher_ = nullptr;
    }
    if (material_) {
        material_->release();
        material_ = nullptr;
    }
    if (physics_) {
        physics_->release();
        physics_ = nullptr;
    }
    if (pvd_) {
        pvd_->disconnect();
        pvd_->release();
        pvd_ = nullptr;
    }
    if (pvdTransport_) {
        pvdTransport_->release();
        pvdTransport_ = nullptr;
    }
    if (foundation_) {
        foundation_->release();
        foundation_ = nullptr;
    }
}

void PhysicsWorld::step(float dt) {
    if (!scene_) {
        return;
    }

    scene_->simulate(dt);
    scene_->fetchResults(true);
}
