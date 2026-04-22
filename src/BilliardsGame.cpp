#include "BilliardsGame.hpp"

#include <PxPhysicsAPI.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <stdexcept>

using namespace physx;

namespace {
constexpr float kTableLength = 4.2f;
constexpr float kTableWidth = 2.2f;
constexpr float kTableThickness = 0.12f;
constexpr float kRailThickness = 0.14f;
constexpr float kRailHeight = 0.16f;
constexpr float kPocketRadius = 0.15f;
constexpr float kBallRadius = 0.057f;
constexpr float kBallMass = 0.17f;
constexpr float kBallRestLinear = 0.12f;
constexpr float kBallRestAngular = 0.22f;
constexpr float kAimSpeed = 1.6f;
constexpr float kPowerStep = 9.0f;
constexpr float kMinPower = 2.5f;
constexpr float kMaxPower = 11.0f;
constexpr float kDefaultPower = 6.0f;
constexpr float kCueLength = 1.3f;
constexpr float kCueWidth = 0.018f;
constexpr float kCueHeight = 0.018f;
constexpr float kCueHitTime = 0.08f;
constexpr float kCueAnimationDuration = 0.18f;
constexpr float kMaxFrameDelta = 1.0f / 30.0f;
constexpr float kWindowTitleRefreshPeriod = 0.15f;

float toDegrees(float radians) {
    return radians * 57.2957795131f;
}
}

BilliardsGame::BilliardsGame(GLFWwindow* window) : window_(window) {
    if (!window_) {
        throw std::runtime_error("GLFW window is null");
    }

    if (!physics_.init()) {
        throw std::runtime_error("Failed to initialize PhysX");
    }

    if (!createScene()) {
        throw std::runtime_error("Failed to create billiards scene");
    }
}

BilliardsGame::~BilliardsGame() {
    destroyScene();
}

void BilliardsGame::reset() {
    destroyScene();
    if (!createScene()) {
        throw std::runtime_error("Failed to reset billiards scene");
    }
}

void BilliardsGame::update(float dt) {
    dt = std::min(dt, kMaxFrameDelta);

    if (resetRequested_) {
        resetRequested_ = false;
        reset();
    }

    handleContinuousInput(dt);
    updateCueAnimation(dt);

    timeAccumulator_ += dt;
    while (timeAccumulator_ >= fixedTimeStep_) {
        physics_.step(fixedTimeStep_);
        processPocketedBalls();
        updateGameState();
        timeAccumulator_ -= fixedTimeStep_;
    }

    titleRefreshTimer_ += dt;
    if (titleRefreshTimer_ >= kWindowTitleRefreshPeriod) {
        titleRefreshTimer_ = 0.0f;
        updateWindowTitle();
    }
}

void BilliardsGame::render() {
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    glViewport(0, 0, width, height);

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.08f, 0.10f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    const float nearPlane = 0.1f;
    const float farPlane = 30.0f;
    const float fov = 45.0f;
    const float top = std::tan(fov * 0.5f * 3.1415926535f / 180.0f) * nearPlane;
    const float right = top * aspect;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-right, right, -top, top, nearPlane, farPlane);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0.0f, -0.75f, -6.4f);
    glRotatef(56.0f, 1.0f, 0.0f, 0.0f);

    drawTable();
    drawPockets();
    drawBalls();
    drawCue();
}

void BilliardsGame::onKey(int key, int action) {
    if (action != GLFW_PRESS) {
        return;
    }

    if (key == GLFW_KEY_ESCAPE) {
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
        return;
    }

    if (key == GLFW_KEY_R) {
        resetRequested_ = true;
        return;
    }

    if (key == GLFW_KEY_SPACE && canShoot()) {
        state_ = GameState::ShotInProgress;
        cueVisible_ = true;
        cueAnimationTime_ = 0.0f;
        impulseApplied_ = false;
        pendingImpulse_ = shotDirection() * shotPower_;
    }
}

bool BilliardsGame::createScene() {
    state_ = GameState::Aim;
    aimAngle_ = 0.0f;
    shotPower_ = kDefaultPower;
    timeAccumulator_ = 0.0f;
    cueAnimationTime_ = 0.0f;
    cueRetreatDistance_ = 0.45f;
    titleRefreshTimer_ = kWindowTitleRefreshPeriod;
    cueVisible_ = true;
    impulseApplied_ = false;
    pendingImpulse_ = PxVec3(0.0f, 0.0f, 0.0f);
    lastWindowTitle_.clear();
    pockets_.clear();
    actorTags_.clear();
    physics_.eventCallback().clear();

    createTable();
    createBalls();
    updateWindowTitle();
    return true;
}

void BilliardsGame::destroyScene() {
    for (auto& ball : balls_) {
        if (ball && ball->body) {
            PxRigidActor* actor = ball->body;
            releaseActor(actor);
            ball->body = nullptr;
        }
    }
    balls_.clear();

    for (auto*& actor : staticActors_) {
        releaseActor(actor);
    }
    staticActors_.clear();
    pockets_.clear();
    actorTags_.clear();
    physics_.eventCallback().clear();
}

void BilliardsGame::createTable() {
    PxPhysics* physics = physics_.physics();
    PxScene* scene = physics_.scene();
    PxMaterial* material = physics_.material();

    auto addStaticBox = [&](const PxVec3& center, const PxVec3& halfExtents) {
        PxTransform transform(center);
        PxRigidStatic* actor = physics->createRigidStatic(transform);
        PxShape* shape = physics->createShape(PxBoxGeometry(halfExtents), *material, true);
        actor->attachShape(*shape);
        shape->release();
        scene->addActor(*actor);
        staticActors_.push_back(actor);
    };

    addStaticBox(PxVec3(0.0f, -kTableThickness * 0.5f, 0.0f), PxVec3(kTableLength * 0.5f, kTableThickness * 0.5f, kTableWidth * 0.5f));
    addStaticBox(PxVec3(0.0f, kRailHeight * 0.5f, kTableWidth * 0.5f + kRailThickness * 0.5f), PxVec3(kTableLength * 0.5f + kRailThickness, kRailHeight * 0.5f, kRailThickness * 0.5f));
    addStaticBox(PxVec3(0.0f, kRailHeight * 0.5f, -kTableWidth * 0.5f - kRailThickness * 0.5f), PxVec3(kTableLength * 0.5f + kRailThickness, kRailHeight * 0.5f, kRailThickness * 0.5f));
    addStaticBox(PxVec3(kTableLength * 0.5f + kRailThickness * 0.5f, kRailHeight * 0.5f, 0.0f), PxVec3(kRailThickness * 0.5f, kRailHeight * 0.5f, kTableWidth * 0.5f));
    addStaticBox(PxVec3(-kTableLength * 0.5f - kRailThickness * 0.5f, kRailHeight * 0.5f, 0.0f), PxVec3(kRailThickness * 0.5f, kRailHeight * 0.5f, kTableWidth * 0.5f));

    const std::array<PxVec3, 6> pocketCenters = {
        PxVec3(-kTableLength * 0.5f + 0.05f, -0.06f, -kTableWidth * 0.5f + 0.05f),
        PxVec3(-kTableLength * 0.5f + 0.05f, -0.06f,  kTableWidth * 0.5f - 0.05f),
        PxVec3(0.0f,                         -0.06f, -kTableWidth * 0.5f + 0.02f),
        PxVec3(0.0f,                         -0.06f,  kTableWidth * 0.5f - 0.02f),
        PxVec3(kTableLength * 0.5f - 0.05f, -0.06f, -kTableWidth * 0.5f + 0.05f),
        PxVec3(kTableLength * 0.5f - 0.05f, -0.06f,  kTableWidth * 0.5f - 0.05f)
    };

    for (const PxVec3& center : pocketCenters) {
        PocketMarker marker {center, kPocketRadius};
        pockets_.push_back(marker);

        PxRigidStatic* pocketActor = physics->createRigidStatic(PxTransform(center));
        PxShape* shape = physics->createShape(PxSphereGeometry(kPocketRadius), *material, true);
        shape->setFlag(PxShapeFlag::eSIMULATION_SHAPE, false);
        shape->setFlag(PxShapeFlag::eTRIGGER_SHAPE, true);
        pocketActor->attachShape(*shape);
        shape->release();

        pocketActor->userData = makeTag(ActorKind::Pocket, nullptr);
        scene->addActor(*pocketActor);
        staticActors_.push_back(pocketActor);
    }
}

void BilliardsGame::createBalls() {
    PxPhysics* physics = physics_.physics();
    PxScene* scene = physics_.scene();
    PxMaterial* material = physics_.material();

    const std::array<PxVec3, 8> palette = {
        PxVec3(0.95f, 0.95f, 0.95f),
        PxVec3(0.92f, 0.81f, 0.15f),
        PxVec3(0.15f, 0.25f, 0.85f),
        PxVec3(0.83f, 0.10f, 0.15f),
        PxVec3(0.50f, 0.12f, 0.62f),
        PxVec3(0.95f, 0.45f, 0.08f),
        PxVec3(0.12f, 0.52f, 0.18f),
        PxVec3(0.45f, 0.20f, 0.10f)
    };

    auto createBall = [&](int id, bool isCueBall, const PxVec3& position, const PxVec3& color) {
        auto ball = std::make_unique<BallEntity>();
        ball->id = id;
        ball->isCueBall = isCueBall;
        ball->color = color;

        PxRigidDynamic* body = physics->createRigidDynamic(PxTransform(position));
        PxShape* shape = physics->createShape(PxSphereGeometry(kBallRadius), *material, true);
        body->attachShape(*shape);
        shape->release();
        PxRigidBodyExt::setMassAndUpdateInertia(*body, kBallMass);
        body->setLinearDamping(0.65f);
        body->setAngularDamping(0.50f);
        body->setSleepThreshold(0.02f);
        body->setSolverIterationCounts(8, 4);
        body->setMaxContactImpulse(250.0f);
        body->setRigidBodyFlag(PxRigidBodyFlag::eENABLE_CCD, true);
        body->userData = makeTag(ActorKind::Ball, ball.get());
        scene->addActor(*body);
        body->setLinearVelocity(PxVec3(0.0f, 0.0f, 0.0f));
        body->setAngularVelocity(PxVec3(0.0f, 0.0f, 0.0f));
        body->putToSleep();

        ball->body = body;
        balls_.push_back(std::move(ball));
    };

    createBall(0, true, PxVec3(-kTableLength * 0.28f, kBallRadius + 0.005f, 0.0f), palette[0]);

    const float rowSpacing = kBallRadius * 2.05f;
    const float colSpacing = kBallRadius * 2.25f;
    const PxVec3 rackOrigin(kTableLength * 0.24f, kBallRadius + 0.005f, 0.0f);

    int id = 1;
    for (int row = 0; row < 5; ++row) {
        const float x = rackOrigin.x + row * rowSpacing;
        const float zStart = -row * colSpacing * 0.5f;
        for (int col = 0; col <= row; ++col) {
            const float z = zStart + col * colSpacing;
            createBall(id, false, PxVec3(x, rackOrigin.y, z), palette[id % palette.size()]);
            ++id;
        }
    }
}

void BilliardsGame::handleContinuousInput(float dt) {
    if (state_ == GameState::Win || state_ == GameState::Lose) {
        return;
    }

    if (canShoot()) {
        if (glfwGetKey(window_, GLFW_KEY_LEFT) == GLFW_PRESS) {
            aimAngle_ += kAimSpeed * dt;
            state_ = GameState::Aim;
        }
        if (glfwGetKey(window_, GLFW_KEY_RIGHT) == GLFW_PRESS) {
            aimAngle_ -= kAimSpeed * dt;
            state_ = GameState::Aim;
        }
        if (glfwGetKey(window_, GLFW_KEY_UP) == GLFW_PRESS) {
            shotPower_ = std::min(kMaxPower, shotPower_ + kPowerStep * dt);
            state_ = GameState::PowerSelect;
        }
        if (glfwGetKey(window_, GLFW_KEY_DOWN) == GLFW_PRESS) {
            shotPower_ = std::max(kMinPower, shotPower_ - kPowerStep * dt);
            state_ = GameState::PowerSelect;
        }
    }
}

void BilliardsGame::updateCueAnimation(float dt) {
    if (!cueVisible_) {
        return;
    }

    if (state_ == GameState::ShotInProgress && !allBallsStopped()) {
        cueVisible_ = false;
        return;
    }

    if (state_ != GameState::ShotInProgress) {
        cueAnimationTime_ = 0.0f;
        cueRetreatDistance_ = 0.45f;
        cueVisible_ = true;
        impulseApplied_ = false;
        return;
    }

    cueAnimationTime_ += dt;
    const float t = std::min(cueAnimationTime_ / kCueAnimationDuration, 1.0f);
    const float ease = 1.0f - (1.0f - t) * (1.0f - t);
    cueRetreatDistance_ = 0.45f * (1.0f - ease);

    if (!impulseApplied_ && cueAnimationTime_ >= kCueHitTime) {
        BallEntity* white = cueBall();
        if (white && white->body && !white->pocketed) {
            white->body->addForce(pendingImpulse_, PxForceMode::eIMPULSE, true);
        }
        impulseApplied_ = true;
    }

    if (cueAnimationTime_ >= kCueAnimationDuration) {
        cueVisible_ = false;
    }
}

void BilliardsGame::processPocketedBalls() {
    const std::vector<BallEntity*> pocketed = physics_.eventCallback().consumePocketed();
    for (BallEntity* ball : pocketed) {
        if (!ball || ball->pocketed) {
            continue;
        }

        ball->pocketed = true;
        if (ball->body) {
            PxRigidActor* actor = ball->body;
            releaseActor(actor);
            ball->body = nullptr;
        }

        if (ball->isCueBall) {
            state_ = GameState::Lose;
            cueVisible_ = false;
        }
    }
}

void BilliardsGame::updateGameState() {
    if (state_ == GameState::Lose) {
        return;
    }

    if (remainingTargetBalls() == 0) {
        state_ = GameState::Win;
        cueVisible_ = false;
        return;
    }

    if (state_ == GameState::ShotInProgress
        && impulseApplied_
        && cueAnimationTime_ >= kCueAnimationDuration
        && allBallsStopped()) {
        state_ = GameState::Aim;
        cueVisible_ = true;
        cueRetreatDistance_ = 0.45f;
        cueAnimationTime_ = 0.0f;
    }
}

void BilliardsGame::updateWindowTitle() {
    std::ostringstream title;
    title << "PhysX Billiards | ";

    switch (state_) {
        case GameState::Aim:
            title << "Aim";
            break;
        case GameState::PowerSelect:
            title << "Power";
            break;
        case GameState::ShotInProgress:
            title << "Shot";
            break;
        case GameState::Win:
            title << "Win";
            break;
        case GameState::Lose:
            title << "Lose";
            break;
    }

    title << " | power=" << static_cast<int>(std::lround(shotPower_));
    title << " | remaining=" << remainingTargetBalls();
    title << " | arrows: aim/power, space: shoot, R: reset";

    const std::string nextTitle = title.str();
    if (nextTitle != lastWindowTitle_) {
        glfwSetWindowTitle(window_, nextTitle.c_str());
        lastWindowTitle_ = nextTitle;
    }
}

bool BilliardsGame::allBallsStopped() const {
    for (const auto& ball : balls_) {
        if (!ball || ball->pocketed || !ball->body) {
            continue;
        }

        if (ball->body->getLinearVelocity().magnitude() > kBallRestLinear) {
            return false;
        }
        if (ball->body->getAngularVelocity().magnitude() > kBallRestAngular) {
            return false;
        }
    }
    return true;
}

bool BilliardsGame::canShoot() const {
    return (state_ == GameState::Aim || state_ == GameState::PowerSelect) && allBallsStopped() && cueBall() && !cueBall()->pocketed;
}

int BilliardsGame::remainingTargetBalls() const {
    int count = 0;
    for (const auto& ball : balls_) {
        if (ball && !ball->isCueBall && !ball->pocketed) {
            ++count;
        }
    }
    return count;
}

PxVec3 BilliardsGame::cueBallPosition() const {
    const BallEntity* white = cueBall();
    if (!white || !white->body) {
        return PxVec3(0.0f, kBallRadius, 0.0f);
    }
    return white->body->getGlobalPose().p;
}

PxVec3 BilliardsGame::shotDirection() const {
    return PxVec3(std::cos(aimAngle_), 0.0f, std::sin(aimAngle_));
}

float BilliardsGame::cueVisualOffset() const {
    if (state_ == GameState::ShotInProgress) {
        return cueRetreatDistance_;
    }
    return 0.45f;
}

BallEntity* BilliardsGame::cueBall() {
    for (auto& ball : balls_) {
        if (ball && ball->isCueBall) {
            return ball.get();
        }
    }
    return nullptr;
}

const BallEntity* BilliardsGame::cueBall() const {
    for (const auto& ball : balls_) {
        if (ball && ball->isCueBall) {
            return ball.get();
        }
    }
    return nullptr;
}

ActorTag* BilliardsGame::makeTag(ActorKind kind, void* payload) {
    actorTags_.push_back(std::make_unique<ActorTag>(ActorTag {kind, payload}));
    return actorTags_.back().get();
}

void BilliardsGame::releaseActor(PxRigidActor*& actor) {
    if (!actor) {
        return;
    }

    if (physics_.scene()) {
        physics_.scene()->removeActor(*actor);
    }
    actor->release();
    actor = nullptr;
}

void BilliardsGame::drawTable() const {
    drawBox(PxVec3(0.0f, -kTableThickness * 0.5f, 0.0f), PxVec3(kTableLength * 0.5f, kTableThickness * 0.5f, kTableWidth * 0.5f), PxVec3(0.07f, 0.42f, 0.22f));
    drawBox(PxVec3(0.0f, kRailHeight * 0.5f, kTableWidth * 0.5f + kRailThickness * 0.5f), PxVec3(kTableLength * 0.5f + kRailThickness, kRailHeight * 0.5f, kRailThickness * 0.5f), PxVec3(0.45f, 0.24f, 0.10f));
    drawBox(PxVec3(0.0f, kRailHeight * 0.5f, -kTableWidth * 0.5f - kRailThickness * 0.5f), PxVec3(kTableLength * 0.5f + kRailThickness, kRailHeight * 0.5f, kRailThickness * 0.5f), PxVec3(0.45f, 0.24f, 0.10f));
    drawBox(PxVec3(kTableLength * 0.5f + kRailThickness * 0.5f, kRailHeight * 0.5f, 0.0f), PxVec3(kRailThickness * 0.5f, kRailHeight * 0.5f, kTableWidth * 0.5f), PxVec3(0.45f, 0.24f, 0.10f));
    drawBox(PxVec3(-kTableLength * 0.5f - kRailThickness * 0.5f, kRailHeight * 0.5f, 0.0f), PxVec3(kRailThickness * 0.5f, kRailHeight * 0.5f, kTableWidth * 0.5f), PxVec3(0.45f, 0.24f, 0.10f));
}

void BilliardsGame::drawPockets() const {
    for (const PocketMarker& pocket : pockets_) {
        drawDisk(PxVec3(pocket.position.x, 0.002f, pocket.position.z), pocket.radius, PxVec3(0.03f, 0.03f, 0.03f));
    }
}

void BilliardsGame::drawBalls() const {
    for (const auto& ball : balls_) {
        if (!ball || ball->pocketed || !ball->body) {
            continue;
        }
        const PxVec3 position = ball->body->getGlobalPose().p;
        drawSphere(position, kBallRadius, ball->color);
    }
}

void BilliardsGame::drawCue() const {
    if (!cueVisible_ || state_ == GameState::Win || state_ == GameState::Lose) {
        return;
    }

    const BallEntity* white = cueBall();
    if (!white || white->pocketed) {
        return;
    }

    const PxVec3 dir = shotDirection().getNormalized();
    const PxVec3 ballPos = cueBallPosition();
    const float offset = cueVisualOffset();
    const PxVec3 center = ballPos - dir * (offset + kCueLength * 0.5f);

    glPushMatrix();
    glTranslatef(center.x, center.y + 0.02f, center.z);
    glRotatef(toDegrees(std::atan2(dir.z, dir.x)), 0.0f, 1.0f, 0.0f);
    drawBox(PxVec3(0.0f, 0.0f, 0.0f), PxVec3(kCueLength * 0.5f, kCueHeight * 0.5f, kCueWidth * 0.5f), PxVec3(0.76f, 0.62f, 0.35f));
    glPopMatrix();
}

void BilliardsGame::drawBox(const PxVec3& center, const PxVec3& halfExtents, const PxVec3& color) {
    glPushMatrix();
    glTranslatef(center.x, center.y, center.z);
    glColor3f(color.x, color.y, color.z);

    glBegin(GL_QUADS);
    glVertex3f(-halfExtents.x, -halfExtents.y,  halfExtents.z);
    glVertex3f( halfExtents.x, -halfExtents.y,  halfExtents.z);
    glVertex3f( halfExtents.x,  halfExtents.y,  halfExtents.z);
    glVertex3f(-halfExtents.x,  halfExtents.y,  halfExtents.z);

    glVertex3f(-halfExtents.x, -halfExtents.y, -halfExtents.z);
    glVertex3f(-halfExtents.x,  halfExtents.y, -halfExtents.z);
    glVertex3f( halfExtents.x,  halfExtents.y, -halfExtents.z);
    glVertex3f( halfExtents.x, -halfExtents.y, -halfExtents.z);

    glVertex3f(-halfExtents.x, -halfExtents.y, -halfExtents.z);
    glVertex3f(-halfExtents.x, -halfExtents.y,  halfExtents.z);
    glVertex3f(-halfExtents.x,  halfExtents.y,  halfExtents.z);
    glVertex3f(-halfExtents.x,  halfExtents.y, -halfExtents.z);

    glVertex3f( halfExtents.x, -halfExtents.y, -halfExtents.z);
    glVertex3f( halfExtents.x,  halfExtents.y, -halfExtents.z);
    glVertex3f( halfExtents.x,  halfExtents.y,  halfExtents.z);
    glVertex3f( halfExtents.x, -halfExtents.y,  halfExtents.z);

    glVertex3f(-halfExtents.x,  halfExtents.y, -halfExtents.z);
    glVertex3f(-halfExtents.x,  halfExtents.y,  halfExtents.z);
    glVertex3f( halfExtents.x,  halfExtents.y,  halfExtents.z);
    glVertex3f( halfExtents.x,  halfExtents.y, -halfExtents.z);

    glVertex3f(-halfExtents.x, -halfExtents.y, -halfExtents.z);
    glVertex3f( halfExtents.x, -halfExtents.y, -halfExtents.z);
    glVertex3f( halfExtents.x, -halfExtents.y,  halfExtents.z);
    glVertex3f(-halfExtents.x, -halfExtents.y,  halfExtents.z);
    glEnd();

    glPopMatrix();
}

void BilliardsGame::drawSphere(const PxVec3& center, float radius, const PxVec3& color, int slices, int stacks) {
    glPushMatrix();
    glTranslatef(center.x, center.y, center.z);
    glColor3f(color.x, color.y, color.z);

    for (int i = 0; i < stacks; ++i) {
        const float lat0 = 3.1415926535f * (-0.5f + static_cast<float>(i) / stacks);
        const float lat1 = 3.1415926535f * (-0.5f + static_cast<float>(i + 1) / stacks);
        const float y0 = std::sin(lat0);
        const float y1 = std::sin(lat1);
        const float r0 = std::cos(lat0);
        const float r1 = std::cos(lat1);

        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= slices; ++j) {
            const float lng = 2.0f * 3.1415926535f * static_cast<float>(j) / slices;
            const float x = std::cos(lng);
            const float z = std::sin(lng);
            glVertex3f(radius * x * r0, radius * y0, radius * z * r0);
            glVertex3f(radius * x * r1, radius * y1, radius * z * r1);
        }
        glEnd();
    }

    glPopMatrix();
}

void BilliardsGame::drawDisk(const PxVec3& center, float radius, const PxVec3& color, int segments) {
    glPushMatrix();
    glTranslatef(center.x, center.y, center.z);
    glColor3f(color.x, color.y, color.z);

    glBegin(GL_TRIANGLE_FAN);
    glVertex3f(0.0f, 0.0f, 0.0f);
    for (int i = 0; i <= segments; ++i) {
        const float angle = 2.0f * 3.1415926535f * static_cast<float>(i) / segments;
        glVertex3f(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
    }
    glEnd();

    glPopMatrix();
}
