#include <cstdio>
#include <cstdlib>
// The part of the physics world that does not depend on the Box2D version. See physics_world.h.
#include "physics/physics_world.h"

#include <algorithm>
#include <cmath>

namespace ab {

namespace {
const float kTwoPi = 6.2831855f;
}

std::unique_ptr<PhysicsWorld> MakePhysicsWorld(Box2DVersion version) {
    if (version == Box2DVersion::V23) return MakePhysicsWorld23();
    return version == Box2DVersion::V22 ? MakePhysicsWorld22() : MakePhysicsWorld21();
}

PhysObject* PhysicsWorld::Find(const std::string& name) const {
    auto it = byName_.find(name);
    return it == byName_.end() ? nullptr : it->second;
}

PhysObject* PhysicsWorld::NewObject(const BodyDef& d, float rollFactor, bool circle) {
    // An object that already has this name is replaced in the hash table by the original; the old
    // body stays in the world. Scripts never reuse a name, so that case is not reproduced here.
    PhysObject* o = new PhysObject();
    o->name = d.name;
    o->id = nextId_++;
    idNames_[o->id] = d.name;
    o->isBird = d.controllable;
    o->recordVelocity = !spaceRules;   // Space: only after setRecordVelocity
    o->zOrder = d.zOrder;
    o->sprite = d.sprite;          // createBox/Circle/Polygon: the sprite is looked up when the body is created
    o->rollFactor = rollFactor;
    o->collision = (circle && !spaceRules) ? true : d.collision;
    o->state[0][0] = o->state[1][0] = o->interpX = d.x;
    o->state[0][1] = o->state[1][1] = o->interpY = d.y;
    return o;
}

void PhysicsWorld::AddObject(PhysObject* o, bool bird) {
    o->body = o->pbody.get();
    objects_.emplace_back(o);
    byName_[o->name] = o;
    exeNames_.Insert(o->name);
    frame_.objects.push_back(o);
    if (bird) frame_.birds.push_back(o);
    if (bird && spaceRules && o->pbody) o->pbody->SetActive(false);   // 0x4899d2: a controllable object is created inactive (b2Body::SetActive 0x496ad0); the launch script activates it
}

// ---- joints

PhysicsWorld::JointRecord* PhysicsWorld::FindJoint(const std::string& name) {
    for (auto& j : joints_)
        if (j->name == name) return j.get();
    return nullptr;
}

void PhysicsWorld::RebuildJointViews() {
    frame_.joints.clear();
    for (auto& j : joints_) frame_.joints.push_back(j->view.get());
}

void PhysicsWorld::DropJointRecord(void* joint) {
    for (size_t i = 0; i < joints_.size(); i++) {
        if (joints_[i]->joint == joint) { joints_.erase(joints_.begin() + i); break; }
    }
    RebuildJointViews();
}

void PhysicsWorld::DestroyJoint(const std::string& name) {
    for (size_t i = 0; i < links_.size(); i++) {
        if (links_[i].name == name) { links_.erase(links_.begin() + i); return; }
    }
    JointRecord* r = FindJoint(name);
    if (!r) return;
    void* j = r->joint;
    DropJointRecord(j);            // Box2D only calls the listener for implicit destruction
    DestroyBox2DJoint(j);
}

void PhysicsWorld::Clear() {
    frame_.objects.clear();
    frame_.birds.clear();
    frame_.joints.clear();
    static const bool creationOrder = std::getenv("AB_CREATIONORDER") != nullptr;   // test: the old order (creation order)
    if (exeDestroyOrder && !creationOrder) {     // (4.9.2) 0x40d2c0: in the order of the exe's object map, then the map is emptied (0x417a10)
        for (const std::string& name : exeNames_.Order()) { auto it = byName_.find(name); if (it != byName_.end() && it->second->pbody) { DestroyBody(it->second); it->second->pbody.reset(); } }
    }
    for (auto& o : objects_) if (o->pbody) DestroyBody(o.get());   // joints go with their bodies (SayGoodbye)
    exeNames_.Empty();
    objects_.clear();
    byName_.clear();
    idNames_.clear();
    joints_.clear();
    links_.clear();
    frame_.accumulator = 0;
}

std::vector<std::string> PhysicsWorld::RemoveObject(const std::string& name) {
    std::vector<std::string> fired;
    PhysObject* o = Find(name);
    if (o) {
        for (size_t i = 0; i < frame_.birds.size(); i++)
            if (frame_.birds[i] == o) { frame_.birds.erase(frame_.birds.begin() + i); break; }
        for (size_t i = 0; i < frame_.objects.size(); i++)
            if (frame_.objects[i] == o) { frame_.objects.erase(frame_.objects.begin() + i); break; }
        for (size_t i = 0; i < sensorPairs_.size();) if (sensorPairs_[i].first == o || sensorPairs_[i].second == o) sensorPairs_.erase(sensorPairs_.begin() + i); else i++;
        DestroyBody(o);        // also destroys the joints on the body
        byName_.erase(name);
        exeNames_.Remove(name);
        idNames_.erase(o->id);
        for (size_t i = 0; i < objects_.size(); i++)
            if (objects_[i].get() == o) { objects_.erase(objects_.begin() + i); break; }
    }
    for (size_t i = 0; i < links_.size();) {
        if (links_[i].end1 == name) {
            PhysObject* victim = Find(links_[i].end2);
            if (victim) {
                victim->destroyPending = true;
                victim->destroyTimer = links_[i].destroyTimer;
                fired.push_back(links_[i].name);
                links_.erase(links_.begin() + i);
                continue;
            }
        }
        i++;
    }
    return fired;
}

// ---- per-object calls

void PhysicsWorld::ApplyImpulse(const std::string& n, float ix, float iy, float px, float py) {
    PhysObject* o = Find(n);
    if (o) o->pbody->ApplyImpulse(ix, iy, px, py);
}

void PhysicsWorld::ApplyForce(const std::string& n, float fx, float fy, float px, float py) {
    PhysObject* o = Find(n);
    if (o) o->pbody->ApplyForce(fx, fy, px, py);
}

bool PhysicsWorld::SetPosition(const std::string& n, float x, float y) {
    PhysObject* o = Find(n);
    if (!o) return false;
    o->pbody->SetTransform(x, y, o->pbody->Angle());
    o->state[0][0] = o->state[1][0] = o->interpX = x;
    o->state[0][1] = o->state[1][1] = o->interpY = y;
    return true;
}

bool PhysicsWorld::SetRotation(const std::string& n, float angle, float& normalized) {
    PhysObject* o = Find(n);
    if (!o) return false;
    float a = std::fmod(angle, kTwoPi);
    if (a < 0) a += kTwoPi;
    o->pbody->SetTransform(o->pbody->PosX(), o->pbody->PosY(), a);
    o->state[0][2] = o->state[1][2] = o->interpAngle = a;
    normalized = a;
    return true;
}

void PhysicsWorld::SetVelocity(const std::string& n, float vx, float vy) {
    PhysObject* o = Find(n);
    if (o && !o->pbody->IsStatic()) o->pbody->SetLinearVelocity(vx, vy);
}

void PhysicsWorld::SetAngularVelocity(const std::string& n, float w) {
    PhysObject* o = Find(n);
    if (o && !o->pbody->IsStatic()) o->pbody->SetAngularVelocity(w);
}

bool PhysicsWorld::BodyCommand(const std::string& n, int cmd, float a, float& result) {
    if (cmd == 8) { gravityForceMultiplier = a; return true; }
    if (cmd == 9) { result = gravityForceMultiplier; return true; }
    if (cmd == 90) { waterForceMultiplier = a; return true; }          // setWaterForceMultiplier 0x40d490
    if (cmd == 91) { result = waterForceMultiplier; return true; }     // getWaterForceMultiplier 0x40d4a0
    if (cmd == 92) { birdWaterDrag = a; return true; }                 // 0x40d4b0
    if (cmd == 93) { objectWaterDrag = a; return true; }               // 0x40d4c0
    PhysObject* o = Find(n);
    if (!o) return false;
    PhysBody& b = *o->pbody;
    if (cmd == 96) { b.SetStatic(a != 0.0f); if (a == 0.0f) b.SetAwake(true); return true; }   // Rio: setStatic(name, on) - the Samba Burst freezes its birds while they dance
    if (cmd == 95) { result = (float)b.Type(); return true; }          // 3.7.1: getBodyType
    if (cmd == 30) { o->filterMask = (int)a; o->filterUsed = true; return true; }   // setFilterMask (3.x)
    if (cmd == 31) { o->filterCat = (int)a; o->filterUsed = true; return true; }    // setFilterCategory (3.x)
    if (cmd == 10) { o->gravMask = (int)a; return true; }
    if (cmd == 11) { o->gravCat = (int)a; return true; }
    if (cmd == 12) { o->gravMin = a; return true; }
    if (cmd == 13) { o->gravMax = a; return true; }
    if (cmd == 14) { o->revertGravity = a != 0; return true; }        // setRevertGravity 0x47a660 (+0x18a)
    if (cmd == 15) { o->revertMulti = a != 0; return true; }          // setRevertGravityWithMultiplier 0x47a6d0 (+0x18b; the multiplier is stored negated at +0x18c, the speed limit at +0x190)
    if (cmd == 16) { o->revertMult = -a; return true; }
    if (cmd == 17) { o->revertMaxSpeed = a; return true; }
    switch (cmd) {
    case 1: b.SetLinearDamping(a); break;
    case 2: b.SetAngularDamping(a); break;
    case 3: b.SetFixedRotation(a != 0); break;
    case 4: b.SetActive(a != 0); break;
    case 5: if (!b.IsStatic()) b.SetLinearVelocity(b.VelX() * a, b.VelY() * a); break;
    case 6: result = b.AngularVelocity(); break;
    case 7: b.SetSensor(a != 0); o->isSensor = a != 0; break;
    default: return false;
    }
    return true;
}

void PhysicsWorld::SetSleeping(const std::string& n, bool sleeping) {
    PhysObject* o = Find(n);
    if (o) o->pbody->SetAwake(!sleeping);   // false: also zeroes velocities, force and torque
}

float PhysicsWorld::GetAngle(const std::string& n) const {
    PhysObject* o = Find(n);
    return o ? o->interpAngle : 0.0f;
}

void PhysicsWorld::GetWorldPoint(const std::string& n, float lx, float ly, float& wx, float& wy) const {
    PhysObject* o = Find(n);
    if (!o) { wx = lx; wy = ly; return; }
    o->pbody->WorldPoint(lx, ly, wx, wy);
}

void PhysicsWorld::SetRolling(const std::string& n, int material, bool rolls, float rollFactor) {
    PhysObject* o = Find(n);
    if (!o) return;
    o->rollMaterial = material;
    o->rolls = rolls;
    o->rollFactor = rollFactor;
}

void PhysicsWorld::SetObjectParameter(const std::string& n, int id, float value) {
    PhysObject* o = Find(n);
    if (!o) return;
    if (id == 9000) {   // the body type (setBodyType): 0 static, 1 dynamic, 2 kinematic
        if (!o->pbody) return;
        if ((int)value == 2) o->pbody->SetKinematic(); else o->pbody->SetStatic((int)value == 0);
        return;
    }
    if (spaceRules) {
        // 0x47ac60 (jump table at 0x47afe0). Scale is always drawn in Space (ids 5, 17, 18); 6/7 are floats the draw code does not read here,
        // 16 is ignoreClassicGravity (the world has no gravity) and 33 is isVisible
        switch (id) {
        case 1: o->drawWithBirds = (int)value == 1; break;
        case 2: o->pbody->SetStatic(value == 0.0f); break;
        case 5: o->scaleX = o->scaleY = value; o->wobDX = o->wobDY = 0; break;
        case 17: o->scaleX = value; break;
        case 18: o->scaleY = value; break;
        case 8: o->flipX = o->flipBase = (int)value == 1; break;
        case 9: o->enableFlipping = (int)value == 1; break;
        case 10: o->disableRotation = (int)value == 1; break;
        case 11: if (starWarsRules) o->noHitWobble = (int)value == 1; break;   // Star Wars +0x150
        case 12: if (starWarsRules) o->ignoreMoving = (int)value == 1; break;   // Star Wars +0x151
        case 15: o->disableImmovable = (int)value == 1; break;
        case 6: if (starWarsRules) o->bounceAmp = value; break;    // Star Wars +0x108: the multiplier of the hit wobble (blocks' bounceAmplitudeMultiplier)
        case 7: if (starWarsRules) o->bounceFreq = value; break;   // +0x104
        case 36: o->groupIndex = (int)value; if (o->pbody) o->pbody->Refilter(); break;      // Star Wars: collisionGroupIndex (+0xf4)
        case 16:                                         // Star Wars: ignoreClassicGravity, the body's gravity scale (+0x8c) is 0 for 1, else 1
            if ((int)value == 1) { o->ownGravityMode = 2; o->ownGravityScale = 0; } else if (o->ownGravityMode == 2) o->ownGravityScale = 1;
            break;
        // the Star Wars natives that set one flag of the object record; the script layer maps them to these ids (200 and up are the engine's own)
        case 200: o->blockCollision = (int)value == 1; break;     // native_setBlockCollisionEnabled (+0x154)
        case 201: o->ignoresScore = (int)value == 1; break;       // native_setIgnoresScore (+0x166)
        case 202: o->keepOrientation = (int)value == 1; break;    // native_setKeepOrientation (+0x164)
        case 203: o->affectedByForceMult = (int)value == 1; break; // native_setAffectedByForceMultipliers (+0x165)
        case 204: o->isWater = (int)value == 1; break;            // native_setIsWater (+0x163)
        case 205: o->waterDensity = value; break;                 // native_setWaterDensity (+0x168)
        case 206: o->isBird = (int)value == 1; break;             // native_setControlled (+0x155)
        case 207: o->birdGravReduce = value; break;               // native_setTimeSinceCollision (+0x138)
        case 19: o->spaceFlagA = (int)value == 1; break;
        case 20: o->spaceActive19e = (int)value == 1; break;
        case 21: o->sensorKind = (int)value; break;
        case 22: o->gravOn = (int)value == 1; break;
        case 25: o->gravMin = value; break;
        case 26: o->gravMax = value; break;
        case 27: o->gravRadius = value; break;
        case 35: o->gravExt = value; break; // +0x178 height = field extent
        case 24: case 28: case 29: break; // isBox +0x164, width +0x174, forceAngle +0x17c: stored only, not read by gravity
        case 31: o->birdGravReduce = value; break;
        case 34: o->stopOnExit = (int)value == 1; break;   // +0x1a5
        case 33: o->hidden = (int)value != 1; break;
        default: break;
        }
        return;
    }
    if (id == 1) {
        o->drawWithBirds = (int)value == 1;
    } else if (id == 2) {
        o->pbody->SetStatic(value == 0.0f);
    } else if (id == 5) {
        o->scaleX = o->scaleY = value;
        o->wobDX = o->wobDY = 0;        // the exe sets the current scale together with the base scale
    } else if (id == 6) {
        o->scaled = (int)value == 1;
    } else if (id == 106) {
        o->bounceAmp = value;
    } else if (id == 107) {
        o->bounceFreq = value;
    } else if (id == 8) {
        o->flipX = o->flipBase = (int)value == 1;
    } else if (id == 9) {
        o->enableFlipping = (int)value == 1;
    } else if (id == 10) {
        o->disableRotation = (int)value == 1;      // 0x41b2c0 draws the sprite upright; the physics is untouched
    } else if (id == 14) {
        o->canGetUp = (int)value == 1;
    } else if (id == 15) {
        o->disableImmovable = (int)value == 1;
    } else if (id == 16) {
        o->disableControllable = (int)value == 1;
    } else if (id == 21) {
        o->sensorKind = (int)value;
    } else if (id == 22) {
        o->gravOn = (int)value == 1;
    } else if (id == 25) {
        o->gravMin = value;
    } else if (id == 26) {
        o->gravMax = value;
    } else if (id == 27) {
        o->gravRadius = value;
    } else if (id == 36) {
        o->groupIndex = (int)value;      // setFilterGroup (Seasons 6.6.2 0x51a30): two objects of the same group never touch
        if (o->pbody) o->pbody->Refilter();   // ... including two that touch already
    }
}

// 0x46f720: a gravitation sensor (kind 2) pulls every dynamic object it touches towards its centre with a force that falls off
// linearly from gravMax at the centre to gravMin at the radius (F = max - |d| / radius * (max - min)), scaled by the object's mass
// and 0.1 and by the game's gravity force multiplier. A sensor without a radius is a field: the force points along its angle.
float PhysicsWorld::BirdGravityFactor(float timer) const {
    if (timer < 0) return gravityForceMultiplier;                     // 0x46f900: before any collision the timer is -1 and the full multiplier applies
    float m = gravityForceMultiplier - timer * Tn("gravity.birdDecay", 1.3f);
    return m > 1 ? m : 1;
}

// The force one gravitation sensor puts on one object (the body of 0x46f720, shared by the real physics and by the aim trail so that the two can never
// disagree). `s` is the sensor, `t` the pulled object, (tx, ty) / (tvx, tvy) its position and velocity, `timer` its bird gravity timer (-1: no
// collision yet) and `mass` its mass. Returns false when the sensor does not pull it (it does not take part in the gravity category, the speed limit
// of setRevertGravityWithMultiplier is reached, the centre of a radial field is hit exactly); otherwise (fx, fy) is the force to apply at the
// object's position. Radial sensors (a radius was set) pull towards their centre with max - distance / radius * (max - min); sensors without a radius are
// directional fields pulling along the axis (-sin, cos) of their angle, measured from the point half an extent along that axis.
bool PhysicsWorld::GravityPull(const PhysObject& s, const PhysObject& t, float tx, float ty, float tvx, float tvy, float timer, float mass, float& fx, float& fy) const {
    if (s.gravMask > -1 && t.gravCat > -1 && (s.gravMask & t.gravCat) == 0) return false;
    float F, ux, uy;
    if (s.gravRadius > -1) {
        float dx = s.pbody->PosX() - tx, dy = s.pbody->PosY() - ty;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len <= 1e-6f) return false;
        F = s.gravMax - len / s.gravRadius * (s.gravMax - s.gravMin);
        ux = dx / len; uy = dy / len;
    } else {
        ux = -s.pbody->RotCol1Y(); uy = s.pbody->RotCol1X();
        float h = s.gravExt * 0.5f;
        float px = s.pbody->PosX() + ux * h - tx, py = s.pbody->PosY() + uy * h - ty;
        float d = std::sqrt(px * px + py * py);
        F = s.gravExt > 0 ? s.gravMax - d / s.gravExt * (s.gravMax - s.gravMin) : s.gravMax;
    }
    float mag = F * mass * Tn("gravity.forceScale", 0.1f);
    if (const char* gd = std::getenv("AB_GRAVDBG")) { static int gn = 0; if ((gd[0] == '1' || s.name == gd) && gn++ < 40) std::fprintf(stderr, "GRAV %s -> %s min=%g max=%g rad=%g ext=%g F=%g dir=%g,%g mass=%g\n", s.name.c_str(), t.name.c_str(), s.gravMin, s.gravMax, s.gravRadius, s.gravExt, F, ux, uy, mass); }
    // Space 1.1.0 for iPhone (0x37522): the bird factor is not used by box sensors, and it fades by 2 a second (the PC's 1.3); a
    // gravity box (Bonus191) pulled birds gravityForceMultiplier (3.28) times too hard
    if (t.isBird && !(phoneSpaceGravity && s.gravRadius <= -1)) {
        if (phoneSpaceGravity && timer >= 0) { float m = gravityForceMultiplier - timer * Tn("gravity.phoneDecay", 2.0f); if (m > 1) mag *= m; }
        else mag *= BirdGravityFactor(timer);
    }
    else if (t.revertGravity) mag *= Tn("gravity.revertFactor", -0.1f);
    else if (t.revertMulti) {
        if (std::sqrt(tvx * tvx + tvy * tvy) >= t.revertMaxSpeed) return false;
        mag *= t.revertMult;
    }
    fx = ux * mag; fy = uy * mag;
    return true;
}

// Angry Birds Stella native_applySensorForces(sensor, object), matched against the iPhone binary (0x55ac4 looks both names up and calls 0x58104):
// - (category of the object & (mask of the sensor | 0x80000000)) must not be 0 when the sensor has a mask (>= 0); the sensor must be on (id 22, +0xff)
//   and a gravitation sensor (id 21 == 2, +0xbc); a water sensor (native_setIsWater, +0x107) goes to the water code (0x58694, the same as Space's)
// - radial (radius > -1): F = max - (max - min) * (distance / radius), towards the sensor's position; the direction is normalised only when the
//   distance is at least FLT_EPSILON (a nearer object gets the unnormalised, near-zero vector)
// - field (no radius): the point half the extent along (-sin, cos) of the sensor's angle, worked out in double from sin / cos rounded to float;
//   F = max - (max - min) * (distance to that point / extent), along (-sin, cos) normalised
// - magnitude F * (mass * 0.1); a controllable object (native_setControlled) gets the gravity force multiplier, or (after its first collision,
//   native_setTimeSinceCollision >= 0) multiplier - 1.3 * time when that is above 1; setRevertGravity multiplies each component by -0.1;
//   setRevertGravityWithMultiplier skips the object at or above its speed limit and multiplies by its (negated) multiplier
// - the force acts at the object's body position (not its centre of mass) and wakes it; static and kinematic bodies take no force
bool PhysicsWorld::ApplySensorForces(const std::string& sensor, const std::string& object) {
    PhysObject* sp = Find(sensor); PhysObject* tp = Find(object);
    if (!sp || !tp || !sp->pbody || !tp->pbody) return false;
    return SensorForces(*sp, *tp);
}

bool PhysicsWorld::ObjectVertices(const std::string& name, std::vector<std::vector<float>>& out) {
    out.clear();
    PhysObject* o = Find(name);
    if (!o || !o->pbody) return false;
    o->pbody->FixturePolygons(out);
    const float x = o->pbody->PosX(), y = o->pbody->PosY();
    for (auto& f : out)
        for (size_t i = 0; i + 1 < f.size(); i += 2) { f[i] += x; f[i + 1] += y; }
    return true;
}

void PhysicsWorld::PushForce(PhysObject& o, float fx, float fy, float px, float py) {
    if (captureForces_) { capFx_ += fx; capFy_ += fy; return; }
    o.pbody->ApplyForce(fx, fy, px, py);
}

bool PhysicsWorld::SensorForces(PhysObject& s, PhysObject& t) {
    if (s.gravMask >= 0 && (t.gravCat & (int)((unsigned)s.gravMask | 0x80000000u)) == 0) return false;
    if (!s.gravOn || s.sensorKind != 2) return false;
    if (s.isWater) { ApplyWater(s, t); return true; }
    const float eps = 1.1920929e-07f;
    const float tx = t.pbody->PosX(), ty = t.pbody->PosY();
    float ux, uy, F;
    if (s.gravRadius > -1.0f) {
        float dx = s.pbody->PosX() - tx, dy = s.pbody->PosY() - ty;
        float len = std::sqrt(dx * dx + dy * dy);
        float k = len / s.gravRadius;
        F = s.gravMax - (s.gravMax - s.gravMin) * k;
        ux = dx; uy = dy;
        if (len >= eps) { float inv = 1.0f / len; ux = dx * inv; uy = dy * inv; }
    } else {
        double a = (double)s.pbody->Angle();
        float c = (float)std::cos(a), sn = (float)std::sin(a);
        double h = (double)s.gravExt * 0.5;
        float px = (float)((double)s.pbody->PosX() - (double)sn * h);
        float py = (float)((double)s.pbody->PosY() + (double)c * h);
        float dx = px - tx, dy = py - ty;
        float d = std::sqrt(dx * dx + dy * dy);
        float k = d / s.gravExt;
        F = s.gravMax - (s.gravMax - s.gravMin) * k;
        ux = -sn; uy = c;
        float len = std::sqrt(ux * ux + uy * uy);
        if (len >= eps) { float inv = 1.0f / len; ux = ux * inv; uy = uy * inv; }
    }
    float mag = F * (t.pbody->Mass() * 0.1f);
    float fx, fy;
    if (t.isBird) {
        float timer = t.birdGravReduce;
        if (timer >= 0) { float m = gravityForceMultiplier + timer * -1.3f; if (m > 1.0f) mag = mag * m; }
        else mag = mag * gravityForceMultiplier;
        fx = ux * mag; fy = uy * mag;
    } else if (t.revertGravity) {
        fx = (mag * ux) * -0.1f; fy = (mag * uy) * -0.1f;
    } else if (t.revertMulti) {
        float vx = t.pbody->VelX(), vy = t.pbody->VelY();
        if (std::sqrt(vx * vx + vy * vy) >= t.revertMaxSpeed) return false;
        fx = (mag * ux) * t.revertMult; fy = (mag * uy) * t.revertMult;
    } else {
        fx = mag * ux; fy = mag * uy;
    }
    if (t.pbody->Type() != 1) return false;                  // b2_dynamicBody only (the engine's Type(): 1 dynamic)
    PushForce(t, fx, fy, tx, ty);
    return true;
}

// 0x41e440: water. `w` is the water sensor (+0x11c minimum, +0x120 maximum, +0x124 radius = ids 25..27, +0x15e = id 34), `o` the object in it.
// The force points at the water's centre (a circle) or straight up (a box), is the buoyancy mass * 0.1 * (density of the object - density of the water)
// scaled from the maximum at the surface to the minimum at full depth, fades out inside the top 1.5 world units of the water, and acts a little to
// the side of the centre when the object leans (so that it rights itself); a drag of mass * coefficient * -velocity always applies.
void PhysicsWorld::ApplyWater(PhysObject& w, PhysObject& o) {
    const float g = gameWorldScale, PI_ = 3.14159265f;
    float wMin = w.gravMin, wMax = w.gravMax, wRad = w.gravRadius;
    float mass = o.pbody->Mass(), ang = o.pbody->Angle();
    float dx = w.pbody->PosX() - o.pbody->PosX(), dy = w.pbody->PosY() - o.pbody->PosY();
    float len = std::sqrt(dx * dx + dy * dy);
    float fVar2 = std::min(wRad, len);
    bool bird = o.isBird && o.birdGravReduce < 0;                       // controlled and no collision yet
    float ux = dx, uy = dy;
    if (len >= 1.1920929e-07f) { ux = 1.0f / len * dx; uy = 1.0f / len * dy; }
    float fVar3 = wRad;
    if (!w.isCircle) {                                                   // a box of water: straight up, depth below its top edge
        fVar3 = w.boxH;
        ux = 0; uy = 1;
        float depth = (fVar3 * 0.5f + w.pbody->PosY()) - o.pbody->PosY();
        if (depth <= 0) depth = 0;
        fVar2 = std::min(depth, fVar3);
    }
    if (w.stopOnExit) { ux = 0; uy = 1; fVar2 = 0; }                     // +0x15e (id 34)
    float F = mass * Tn("water.buoyancy", 0.1f) * (o.waterDensity - w.waterDensity) * (wMax - (wMax - wMin) * (fVar2 / fVar3));
    if (std::getenv("AB_SIMDBG")) std::fprintf(stderr, "WATERDBG circle=%d boxH=%g rad=%g min=%g max=%g f2=%g f3=%g dens=%g,%g g=%g F=%g\n", (int)w.isCircle, w.boxH, wRad, wMin, wMax, fVar2, fVar3, o.waterDensity, w.waterDensity, g, F);
    if (bird) F = waterForceMultiplier * F;
    float band = std::min(g * Tn("water.band", 1.5f), fVar3);
    float offX = 0, offY = 0;
    if (fVar3 - band < fVar2 && !bird) {
        float ratio = (fVar3 - fVar2) / band;
        F = ratio * F;
        float vx = std::cos(ang), vy = std::sin(ang);
        if (o.boxW < o.boxH) { vx = std::cos(ang + PI_ * 0.5f); vy = std::sin(ang + PI_ * 0.5f); }
        float dot = vx * ux + vy * uy;
        offX = dot * vx * (1 - ratio); offY = dot * vy * (1 - ratio);
    }
    if (o.keepOrientation) { offX = std::cos(ang - PI_ * 0.5f) * Tn("water.keepOrientationOffset", 0.25f); offY = std::sin(ang - PI_ * 0.5f) * Tn("water.keepOrientationOffset", 0.25f); }
    float size = g;
    if (!o.isCircle) {                                                   // the aspect ratio of a box moves the push point further out
        float lo = std::min(o.boxW, o.boxH), hi = std::max(o.boxW, o.boxH);
        size = (lo > 0 ? hi / lo : 1.0f) * Tn("water.boxPushFactor", 0.25f) * g;
    }
    float vx = o.pbody->VelX(), vy = o.pbody->VelY();
    if (-g * Tn("water.pushSpeedLimit", 15.0f) < uy * vy + ux * vx || bird)
        PushForce(o, F * ux, F * uy, o.pbody->PosX() + size * offX, o.pbody->PosY() + size * offY);
    float drag = (bird ? birdWaterDrag : objectWaterDrag) * mass;        // always, whatever the depth
    PushForce(o, -vx * drag, -vy * drag, o.pbody->PosX(), o.pbody->PosY());
}

int PhysicsWorld::SensorPair(PhysObject* sen, PhysObject* other, bool enter) {
    if (enter) sensorPairs_.push_back({sen, other});
    else {
        bool found = false;
        for (size_t i = 0; i < sensorPairs_.size(); i++)
            if (sensorPairs_[i].first == sen && sensorPairs_[i].second == other) { sensorPairs_.erase(sensorPairs_.begin() + i); found = true; break; }
        if (!found) return -1;
    }
    int left = 0;
    for (const auto& pr : sensorPairs_) if (pr.second == other) left++;
    return left;
}

// 0x474250 / 0x46f720: every awake object applies the force of each gravitation sensor it currently touches (the contact list, not a distance scan)
void PhysicsWorld::ApplyGravitySensors(float dt) {
    ApplyOwnGravity();
    // 0x483500 goes through the objects and, for each one whose body is awake, 0x474250 walks that object's own list of touching sensors from the last
    // entry to the first (the order matters for the rounding of the summed force). A sleeping object is not pulled at all, whatever its sensors do, and
    // an object of kind 5 or 7 is skipped. 0x46f720 only tests the sensor kind (+0x15c == 2): the flag set by parameter 22 (+0x19f) is stored but never read.
    for (size_t i = sensorPairs_.size(); i-- > 0;) {
        PhysObject& s = *sensorPairs_[i].first; PhysObject& t = *sensorPairs_[i].second;
        if (const char* gd = std::getenv("AB_GRAVDBG")) { static int pn = 0; if (s.name == gd && pn++ < 30) std::fprintf(stderr, "GPAIR %s -> %s kind=%d tkind=%d awake=%d static=%d\n", s.name.c_str(), t.name.c_str(), s.sensorKind, t.sensorKind, t.pbody ? (int)t.pbody->IsAwake() : -1, t.pbody ? (int)t.pbody->IsStatic() : -1); }
        if (!s.pbody || !t.pbody || s.sensorKind != 2 || t.sensorKind == 5 || t.sensorKind == 7 || !t.pbody->IsAwake()) continue;
        if (t.pbody->IsStatic()) continue;
        if (starWarsRules && !s.gravOn) continue;                       // 0x423270 only acts for a sensor with parameter 22 set
        if (starWarsRules && s.isWater) { ApplyWater(s, t); continue; }
        if (s.gravMask > -1 && t.gravCat > -1 && (s.gravMask & t.gravCat) == 0) continue;
        float fx, fy;
        if (GravityPull(s, t, t.pbody->PosX(), t.pbody->PosY(), t.pbody->VelX(), t.pbody->VelY(), t.birdGravReduce, t.pbody->Mass(), fx, fy))
            t.pbody->ApplyForce(fx, fy, t.pbody->PosX(), t.pbody->PosY());
    }
    // 0x483537: the exe goes through its objects in name order and advances an object's timer right after that object's own turn, so the sensors
    // (names like BLOCK_SENSOR_...) have pulled the bird with the old value before it runs by one fixed step
    for (const auto& bo : objects_)
        if (starWarsRules) { if ((bo->isBird || bo->affectedByForceMult) && bo->birdGravReduce >= 0) bo->birdGravReduce += dt; }   // 0x432f5c: +0x138 grows while it is 0 or more for controlled / force-multiplied objects
        else if (bo->isBird && bo->birdGravReduce >= 0) bo->birdGravReduce += dt;
}

// ---- gravity of one object. Box2D 2.2 applies the world's gravity to every body (b2Body::SetGravityScale only exists from 2.3), so an object
// with a gravity of its own gets the difference as a force: m * (own - world). Together with the world's gravity the body then accelerates by
// exactly its own value. Only awake dynamic bodies are pushed (a body that sleeps is woken when the gravity is set); the force goes through the
// centre of mass, so the body does not start to spin.
bool PhysicsWorld::SetOwnGravityVector(const std::string& n, float gx, float gy) {
    PhysObject* o = Find(n);
    if (!o) return false;
    o->ownGravityMode = 1; o->ownGravityX = gx; o->ownGravityY = gy;
    if (o->pbody && !o->pbody->IsStatic()) o->pbody->SetAwake(true);
    return true;
}

bool PhysicsWorld::SetOwnGravityScale(const std::string& n, float scale) {
    PhysObject* o = Find(n);
    if (!o) return false;
    o->ownGravityMode = 2; o->ownGravityScale = scale;
    if (o->pbody && !o->pbody->IsStatic()) o->pbody->SetAwake(true);
    return true;
}

bool PhysicsWorld::ResetOwnGravity(const std::string& n) {
    PhysObject* o = Find(n);
    if (!o) return false;
    o->ownGravityMode = 0;
    return true;
}

bool PhysicsWorld::GetOwnGravity(const std::string& n, int& mode, float& gx, float& gy, float& scale) const {
    for (const auto& o : objects_)
        if (o->name == n) {
            float wx, wy; GetGravity(wx, wy);
            mode = o->ownGravityMode; scale = o->ownGravityScale;
            if (mode == 1) { gx = o->ownGravityX; gy = o->ownGravityY; }
            else if (mode == 2) { gx = wx * scale; gy = wy * scale; }
            else { gx = wx; gy = wy; scale = 1; }
            return true;
        }
    return false;
}

void PhysicsWorld::ApplyOwnGravity() {
    float wx, wy;
    GetGravity(wx, wy);
    for (const auto& o : objects_) {
        if (o->ownGravityMode == 0 || !o->pbody || o->pbody->IsStatic() || !o->pbody->IsAwake()) continue;
        float gx = o->ownGravityMode == 1 ? o->ownGravityX : wx * o->ownGravityScale;
        float gy = o->ownGravityMode == 1 ? o->ownGravityY : wy * o->ownGravityScale;
        float m = o->pbody->Mass();
        o->pbody->ApplyForce(m * (gx - wx), m * (gy - wy), o->pbody->PosX(), o->pbody->PosY());
    }
}

// predictCollision: what a hit between two objects would do. The contact comes from the real shapes (the closest points of every fixture pair, so a box
// corner or a polygon edge is found where it really is); the hit is the one Box2D's contact solver computes for a single contact point: a normal impulse
// that gives the bounce, a friction impulse along the tangent clamped by the Coulomb cone, both applied at the contact point so that the bodies' rotation
// (their inertia and spin) takes part. `restitution` < 0 means "as the fixtures say" (the larger of the two, like Box2D), and Box2D's velocity threshold
// of 1 applies (a slow touch does not bounce).
CollisionPrediction PhysicsWorld::PredictCollision(const std::string& an, const std::string& bn, float restitution, const float* vel) const {
    CollisionPrediction r;
    const PhysObject* a = nullptr; const PhysObject* b = nullptr;
    for (const auto& o : objects_) { if (o->name == an) a = o.get(); if (o->name == bn) b = o.get(); }
    if (!a || !b || !a->pbody || !b->pbody || a == b) return r;                 // the safe exit: valid stays false
    r.valid = true;
    r.filtered = !ShouldCollideObjects(a, b) || a->isSensor || b->isSensor;
    const PhysBody& pa = *a->pbody; const PhysBody& pb = *b->pbody;
    const bool sa = pa.IsStatic(), sb = pb.IsStatic();
    float cax, cay, cbx, cby;                                                   // centres of mass
    pa.CenterOfMass(cax, cay); pb.CenterOfMass(cbx, cby);
    float dx = cbx - cax, dy = cby - cay;
    r.distance = std::sqrt(dx * dx + dy * dy);
    // The contact: closest points of the real shapes when the body can tell, otherwise the line between the centres
    float px, py, ax, ay, bx, by, core = 0, ra = 0, rb = 0;
    if (pa.ClosestPoints(pb, ax, ay, bx, by, core, ra, rb)) {
        r.exactShapes = true;
        if (core > 1e-6f) {
            r.nx = (bx - ax) / core; r.ny = (by - ay) / core;
            r.gap = core - ra - rb;
            px = 0.5f * ((ax + r.nx * ra) + (bx - r.nx * rb)); py = 0.5f * ((ay + r.ny * ra) + (by - r.ny * rb));
        } else {                                                                // the cores overlap: push along the line between the centres
            if (r.distance > 1e-6f) { r.nx = dx / r.distance; r.ny = dy / r.distance; } else { r.nx = 0; r.ny = 1; }
            r.gap = -(ra + rb);
            px = 0.5f * (ax + bx); py = 0.5f * (ay + by);
        }
    } else {
        if (r.distance > 1e-6f) { r.nx = dx / r.distance; r.ny = dy / r.distance; } else { r.nx = 0; r.ny = 1; }
        auto reach = [&](const PhysObject* o) {                                 // fallback: circles by radius, other shapes by their box
            BodyInfo bi = Inspect(o->name);
            if (bi.shapeRadius > 0) return bi.shapeRadius;
            float x0, y0, x1, y1;
            if (!o->pbody->Bounds(x0, y0, x1, y1)) return 0.0f;
            return 0.5f * (x1 - x0) * std::fabs(r.nx) + 0.5f * (y1 - y0) * std::fabs(r.ny);
        };
        r.gap = r.distance - reach(a) - reach(b);
        px = 0.5f * (cax + cbx); py = 0.5f * (cay + cby);
    }
    r.contactX = px; r.contactY = py;
    // Lever arms from each centre of mass to the contact point (zero without real shapes, so there is no spin then)
    const float rax = r.exactShapes ? px - cax : 0, ray = r.exactShapes ? py - cay : 0, rbx = r.exactShapes ? px - cbx : 0, rby = r.exactShapes ? py - cby : 0;
    // A velocity given by the caller replaces the body's own (a static body stays at rest); a NaN entry keeps the body's velocity
    auto pick = [&](int i, float own) { return vel && vel[i] == vel[i] ? vel[i] : own; };
    const float avx = sa ? 0 : pick(0, pa.VelX()), avy = sa ? 0 : pick(1, pa.VelY()), bvx = sb ? 0 : pick(2, pb.VelX()), bvy = sb ? 0 : pick(3, pb.VelY());
    const float aw = sa ? 0 : pa.AngularVelocity(), bw = sb ? 0 : pb.AngularVelocity();
    r.massA = sa ? 0 : pa.Mass(); r.massB = sb ? 0 : pb.Mass();
    const float ia = r.massA > 0 ? 1.0f / r.massA : 0, ib = r.massB > 0 ? 1.0f / r.massB : 0;
    const float iA = sa || pa.Inertia() <= 0 ? 0 : 1.0f / pa.Inertia(), iB = sb || pb.Inertia() <= 0 ? 0 : 1.0f / pb.Inertia();
    // Velocity of each body at the contact point (linear velocity plus spin), and of B seen from A
    const float apx = avx - aw * ray, apy = avy + aw * rax, bpx = bvx - bw * rby, bpy = bvy + bw * rbx;
    r.relVx = bpx - apx; r.relVy = bpy - apy;
    const float tx = r.ny, ty = -r.nx;                                          // the tangent: the normal turned by 90 degrees
    const float vn = r.relVx * r.nx + r.relVy * r.ny, vt = r.relVx * tx + r.relVy * ty;
    r.closingSpeed = -vn; r.normalSpeed = vn; r.tangentSpeed = vt;
    r.friction = std::sqrt(std::max(0.0f, pa.Friction()) * std::max(0.0f, pb.Friction()));
    const float eFix = std::max(pa.Restitution(), pb.Restitution());
    r.restitution = restitution >= 0 ? restitution : eFix;
    r.aVx = avx; r.aVy = avy; r.bVx = bvx; r.bVy = bvy; r.aAngVel = aw; r.bAngVel = bw;
    if (r.closingSpeed > 1e-6f) r.timeToContact = r.gap > 0 ? r.gap / r.closingSpeed : 0;
    r.collides = !r.filtered && r.closingSpeed > 1e-6f && (ia + ib) > 0;
    if (r.collides) {
        auto cross = [](float x0, float y0, float x1, float y1) { return x0 * y1 - y0 * x1; };
        const float rnA = cross(rax, ray, r.nx, r.ny), rnB = cross(rbx, rby, r.nx, r.ny);
        const float kn = ia + ib + iA * rnA * rnA + iB * rnB * rnB;
        const float e = vn < -1.0f ? r.restitution : 0.0f;                      // Box2D's velocity threshold: slow contacts do not bounce
        r.impulse = kn > 0 ? -(1.0f + e) * vn / kn : 0.0f;
        const float rtA = cross(rax, ray, tx, ty), rtB = cross(rbx, rby, tx, ty);
        const float kt = ia + ib + iA * rtA * rtA + iB * rtB * rtB;
        float jt = kt > 0 ? -vt / kt : 0.0f;
        const float limit = r.friction * r.impulse;
        jt = std::max(-limit, std::min(limit, jt));                            // Coulomb friction: no more than friction * normal impulse
        r.tangentImpulse = jt;
        const float Px = r.impulse * r.nx + jt * tx, Py = r.impulse * r.ny + jt * ty;
        r.aVx = avx - ia * Px; r.aVy = avy - ia * Py; r.aAngVel = aw - iA * cross(rax, ray, Px, Py);
        r.bVx = bvx + ib * Px; r.bVy = bvy + ib * Py; r.bAngVel = bw + iB * cross(rbx, rby, Px, Py);
        auto energy = [&](float m, float i, float vx, float vy, float w) { return 0.5f * m * (vx * vx + vy * vy) + (i > 0 ? 0.5f * w * w / i : 0.0f); };
        const float before = energy(r.massA, iA, avx, avy, aw) + energy(r.massB, iB, bvx, bvy, bw);
        const float after = energy(r.massA, iA, r.aVx, r.aVy, r.aAngVel) + energy(r.massB, iB, r.bVx, r.bVy, r.bAngVel);
        r.energyLost = before - after;
    }
    return r;
}

// The aim trail (updateBirdTrajectoryTable, 0x479ab0). Retail does not run a formula: it takes the dummy bird, and for `steps` fixed steps lets every
// gravitation sensor whose shape overlaps the bird push it through the very function the real physics uses (0x46f720), integrates the bird on its
// own (`steps` of `h` seconds: simulationIterations steps of objects.currentTimeStep * simulationTimeStepMultiplier, 0x479b1a) with b2World's free-flight integrator (0x497d50: velocity += h * (gravity + invMass * force), damping clamp(1 - h * d, 0, 1), the
// maximum translation of 2 per step, position += h * velocity; no collisions), clears the forces and stores the position every `every` steps (simulationStorePointsSampler). The bird's gravity timer does not run inside the trail (0x479ab0 never advances it). This
// reproduces that loop on copies of the bird's position and velocity, so the real bird is never touched. A radial sensor overlaps the bird while
// the centre distance is within the sensor's radius plus the bird's radius, a field while the bird's box touches the sensor's box.
void PhysicsWorld::SimulateTrajectory(const std::string& n, int steps, int every, float h, std::vector<std::pair<float, float>>& out) {
    PhysObject* o = Find(n);
    if (!o || !o->pbody) return;
    float x = o->pbody->PosX(), y = o->pbody->PosY(), vx = o->pbody->VelX(), vy = o->pbody->VelY();
    float damp = o->pbody->LinearDamping(), mass = o->pbody->Mass(), invMass = mass > 0 ? 1.0f / mass : 0.0f, r = o->pbody->ShapeRadius();
    float wgx = 0, wgy = 0; GetGravity(wgx, wgy);
    if (stellaRules) {
        // Stella's updateBirdTrajectoryTable (0x35fa8): BirdSimulation is woken, then every step (i from 0): each gravitation sensor whose first
        // fixture overlaps the bird's (b2TestOverlap, 0x5b6458) gets 0x58104 (the native_applySensorForces force, water included), the additional
        // bird gravity (+0x138) adds a force of that times the mass straight down when above 0, the bird alone is stepped (0x5c6b90), its forces
        // cleared (0x5c6b30), and its position stored when i % simulationStorePointsSampler is 0 (the first point is after the first step)
        float ang = o->pbody->Angle(), w = o->pbody->AngularVelocity();
        for (int i = 0; i < steps; i++) {
            o->pbody->SetTransform(x, y, ang);
            o->pbody->SetLinearVelocity(vx, vy);
            captureForces_ = true; capFx_ = capFy_ = 0;
            for (const auto& so : objects_) {
                PhysObject& s = *so;
                if (s.sensorKind != 2 || !s.pbody || &s == o) continue;
                if (o->pbody->OverlapAt(*s.pbody, x, y) == 0) continue;
                SensorForces(s, *o);
            }
            captureForces_ = false;
            float fx = capFx_, fy = capFy_;
            if (std::getenv("AB_SIMDBG")) std::fprintf(stderr, "SIMDBG %d x=%g y=%g vx=%g vy=%g f=%g,%g\n", i, x, y, vx, vy, fx, fy);
            if (additionalBirdGravity > 0) fy += additionalBirdGravity * mass;
            vx += h * (wgx + invMass * fx); vy += h * (wgy + invMass * fy);
            float k = 1.0f - h * damp; k = k < 0 ? 0 : (k > 1 ? 1 : k);
            vx *= k; vy *= k;
            float tx = h * vx, ty = h * vy;
            if (tx * tx + ty * ty > 4.0f) { float q = 2.0f / std::sqrt(tx * tx + ty * ty); vx *= q; vy *= q; }
            x += h * vx; y += h * vy;
            if (every > 0 && i % every == 0) out.push_back({x, y});
        }
        o->pbody->SetTransform(x, y, ang);                               // the retail simulation steps the real body, so it is left where the flight ended
        o->pbody->SetLinearVelocity(vx, vy);
        o->pbody->SetAngularVelocity(w);
        return;
    }
    float timer = o->birdGravReduce;
    if (std::getenv("AB_TRAJDBG")) std::fprintf(stderr, "TRAJ0 x=%.3f y=%.3f v=%.3f,%.3f h=%g steps=%d every=%d m=%g isBird=%d cat=%d mult=%g\n", x, y, vx, vy, h, steps, every, mass, (int)o->isBird, o->gravCat, gravityForceMultiplier);
    for (int i = 0; i < steps; i++) {
        float fx = 0, fy = 0;
        for (const auto& so : objects_) {                                // 0x479bf0: the sensors in their list order
            const PhysObject& s = *so;
            if (s.sensorKind != 2 || !s.pbody || &s == o) continue;
            int hit = o->pbody->OverlapAt(*s.pbody, x, y);               // 0x479c05: b2TestOverlap of the two first fixtures' shapes
            if (hit == 0) continue;
            if (s.gravMask > -1 && o->gravCat > -1 && (s.gravMask & o->gravCat) == 0) continue;   // 0x46f720 starts with this filter, so the aim trail honours it too
            if (hit < 0) {                                               // a build that cannot ask (Box2D 2.1): the radius / box approximation
                float x0, y0, x1, y1;
                if (s.gravRadius > -1) {
                    float dx = s.pbody->PosX() - x, dy = s.pbody->PosY() - y, reach = s.gravRadius + r;
                    if (dx * dx + dy * dy > reach * reach) continue;
                } else if (!s.pbody->Bounds(x0, y0, x1, y1) || x + r < x0 || x - r > x1 || y + r < y0 || y - r > y1) continue;
            }
            float px, py;
            if (GravityPull(s, *o, x, y, vx, vy, timer, mass, px, py)) { fx += px; fy += py; }
        }
        vx += h * (wgx + invMass * fx); vy += h * (wgy + invMass * fy);  // 0x497d87: the world's gravity plus the force times the inverse mass
        float k = 1.0f - h * damp; k = k < 0 ? 0 : (k > 1 ? 1 : k);      // 0x497dea: the 2.3 damping clamp
        vx *= k; vy *= k;
        float tx = h * vx, ty = h * vy;
        if (tx * tx + ty * ty > 4.0f) { float q = 2.0f / std::sqrt(tx * tx + ty * ty); vx *= q; vy *= q; }   // 0x497e9c: b2_maxTranslation
        x += h * vx; y += h * vy;
        if (every > 0 && (i + 1) % every == 0) out.push_back({x, y});
    }
}

void PhysicsWorld::SetMaterial(const std::string& n, const std::string& material) {
    PhysObject* o = Find(n);
    if (!o) return;
    if (material.compare(0, 4, "wood") == 0) o->rollMaterial = kRollWood;
    if (material.compare(0, 4, "rock") == 0) o->rollMaterial = kRollRock;
    if (material.compare(0, 5, "light") == 0) o->rollMaterial = kRollLight;
    if (starWarsRules && material == "propeller") o->rollMaterial = kRollPropeller;   // 0x42943x: only the exact name
}

void PhysicsWorld::SetSpriteName(const std::string& n, const std::string& sprite) {
    if (PhysObject* o = Find(n)) o->sprite = sprite;
}

void PhysicsWorld::SetTextureName(const std::string& n, const std::string& texture) {
    if (PhysObject* o = Find(n)) o->texture = texture;
}

// ---- contacts

ContactObject PhysicsWorld::MakeContactObject(const PhysObject& o) {
    ContactObject c;
    c.name = o.name;
    c.controllable = o.isBird;
    c.mass = o.pbody->Mass();
    c.velocity.x = o.pbody->VelX();
    c.velocity.y = o.pbody->VelY();
    return c;
}

void PhysicsWorld::ApplyVelocityChange(const VelocityChange& v) {
    PhysObject* o = Find(v.name);
    if (!o) return;
    if (v.immediate) {
        if (!o->pbody->IsStatic()) o->pbody->SetLinearVelocity(v.velocity.x, v.velocity.y);
    } else {
        o->pendingVelocity = true;
        o->pendingVx = v.velocity.x;
        o->pendingVy = v.velocity.y;
    }
}

// 0x40c440. Collide only if both objects have `collision` set, except that a circle created with
// z_order 999 never collides with an object whose material is "immovable".
bool PhysicsWorld::ShouldCollideObjects(const PhysObject* a, const PhysObject* b) const {
    if (a && b && (a->filterUsed || b->filterUsed) && (!(a->filterMask & b->filterCat) || !(b->filterMask & a->filterCat))) return false;   // setFilterMask / setFilterCategory
    // (4.6) setFilterGroup in every game, not only Star Wars: two objects of the same group never touch (the group above 0 as in Star Wars, below 0 as Box2D's own groups)
    if (a && b && a->groupIndex != 0 && a->groupIndex == b->groupIndex) return false;
    bool base = ShouldCollideBase(a, b);
    if (luaFilter && a && b) { int v = luaFilter(a, b); if (v == 0) return false; if (v == 1) return true; }
    return base;
}
bool PhysicsWorld::ShouldCollideBase(const PhysObject* a, const PhysObject* b) const {
    if (!a || !b) return true;
    if (starWarsRules) {
        // Angry Birds Star Wars, 0x410e70 (fields: group +0xf4, kind +0x110, flag19 +0x13d, flag20 +0x157, immovable-off +0x152, collision +0x153, blockCollision +0x154, controlled +0x155)
        auto t57 = [](const PhysObject* o) { return o->sensorKind == 5 || o->sensorKind == 7; };
        if (a->groupIndex == b->groupIndex && a->groupIndex > 0 && b->groupIndex > 0) return false;
        const bool anyA = a->spaceFlagA || b->spaceFlagA;
        if (anyA && (t57(a) || t57(b))) return true;
        if (!a->collision || !b->collision) return false;
        if (a->sensorKind == 7 && b->isBird) return false;
        if (b->sensorKind == 7 && a->isBird) return false;
        if (anyA && (a->spaceActive19e || b->spaceActive19e)) return false;
        if (t57(a) && t57(b)) return false;
        const int ta = a->sensorKind, tb = b->sensorKind;
        if ((ta == 6 || tb == 6) && (a->isBird || b->isBird)) return false;
        if (a->disableImmovable && materialOf && materialOf(*b).compare(0, 9, "immovable") == 0) return false;
        if (b->disableImmovable && materialOf && materialOf(*a).compare(0, 9, "immovable") == 0) return false;
        if (!a->isBird && !b->isBird && ta != 6 && tb != 6) {
            if (ta == 5 && tb != ta) return false;
            if (tb == 5 && ta != tb) return false;
        }
        // an object with blockCollision false collides only with the materials in its collisionMaterials list
        auto listed = [&](const PhysObject* owner, const PhysObject* other) {
            if (!collisionMaterialsOf || !materialOf) return false;
            const std::string m = materialOf(*other);
            for (const std::string& s : collisionMaterialsOf(*owner)) if (s == m) return true;
            return false;
        };
        if (!a->blockCollision) return listed(a, b);
        if (!b->blockCollision) return listed(b, a);
        return true;
    }
    if (spaceRules) {
        // Angry Birds Space, 0x4624e0 (T is the object's +0x15c type: 5, 6 and 7 are special; ctl is the controllable byte +0x19c)
        auto t57 = [](const PhysObject* o) { return o->sensorKind == 5 || o->sensorKind == 7; };
        bool anyA = a->spaceFlagA || b->spaceFlagA;
        if (anyA && (t57(a) || t57(b))) return true;
        if (!a->collision || !b->collision) return false;
        if (a->sensorKind == 7 && b->isBird) return false;
        if (b->sensorKind == 7 && a->isBird) return false;
        if (a->spaceFlagA) return false;
        if (b->spaceFlagA && (a->spaceActive19e || b->spaceActive19e)) return false;
        if (t57(a) && t57(b)) return false;
        int ta = a->sensorKind, tb = b->sensorKind;
        if (ta == 6 || tb == 6) { if (a->isBird || b->isBird) return false; }
        bool aImm = a->disableImmovable, bImm = b->disableImmovable;
        if (aImm && materialOf && materialOf(*b).compare(0, 9, "immovable") == 0) return false;
        if (bImm && materialOf && materialOf(*a).compare(0, 9, "immovable") == 0) return false;
        if (!a->isBird && !b->isBird && ta != 6 && tb != 6) {
            if (ta == 5 && tb != ta) return false;
            if (tb == 5 && ta != tb) return false;
        }
        return true;
    }
    bool collide = a->collision && b->collision;
    // the original compares the first 9 bytes only
    if (a->special999 && materialOf && materialOf(*b).compare(0, 9, "immovable") == 0) collide = false;
    if (b->special999 && materialOf && materialOf(*a).compare(0, 9, "immovable") == 0) collide = false;
    if (a->disableImmovable && materialOf && materialOf(*b).compare(0, 9, "immovable") == 0) collide = false;
    if (b->disableImmovable && materialOf && materialOf(*a).compare(0, 9, "immovable") == 0) collide = false;
    if (a->disableControllable && b->isBird) collide = false;
    if (b->disableControllable && a->isBird) collide = false;
    if (!colliderRules_.pair[a->colliderType & (kColliderTypes - 1)][b->colliderType & (kColliderTypes - 1)]) collide = false;
    return collide;
}

// ---- Angry Birds Rio queries

void PhysicsWorld::SetRecordVelocity(const std::string& n, bool on) {
    if (PhysObject* o = Find(n)) { o->recordVelocity = on; o->recordAngle = on; }
}

bool PhysicsWorld::GetVelocity(const std::string& n, float& vx, float& vy) const {
    PhysObject* o = Find(n);
    if (!o || !o->pbody) { vx = vy = 0; return false; }
    vx = o->pbody->VelX(); vy = o->pbody->VelY();
    return true;
}

float PhysicsWorld::GetSpeed(const std::string& n) const {
    PhysObject* o = Find(n);
    return o ? std::sqrt(o->pbody->VelX() * o->pbody->VelX() + o->pbody->VelY() * o->pbody->VelY()) : 0.0f;
}

bool PhysicsWorld::HasMovingObjects(float tolerance) const {
    for (const auto& o : objects_) {
        if (o->pbody->IsStatic() || !o->pbody->IsAwake()) continue;
        float speed = std::sqrt(o->pbody->VelX() * o->pbody->VelX() + o->pbody->VelY() * o->pbody->VelY());
        if (speed > tolerance || std::fabs(o->pbody->AngularVelocity()) > tolerance) return true;
    }
    return false;
}

void PhysicsWorld::GetLocalPoint(const std::string& n, float wx, float wy, float& lx, float& ly) const {
    PhysObject* o = Find(n);
    if (!o) { lx = wx; ly = wy; return; }
    o->pbody->LocalPoint(wx, wy, lx, ly);
}

void PhysicsWorld::SetColliderType(const std::string& n, int type) {
    PhysObject* o = Find(n);
    if (o && type >= 0 && type < kColliderTypes) o->colliderType = type;
}
int PhysicsWorld::ColliderType(const std::string& n) const {
    PhysObject* o = Find(n);
    return o ? o->colliderType : -1;
}
void PhysicsWorld::SetDecoration(const std::string& n, const std::string& sprite, int amount, float increment, float scale) {
    if (PhysObject* o = Find(n)) { o->decoSprite = sprite; o->decoAmount = amount; o->decoIncrement = increment; o->decoScale = scale; }
}
void PhysicsWorld::SetSpriteLook(const std::string& n, int what, float a, float b) {
    PhysObject* o = Find(n);
    if (!o) return;
    if (what == 0) {                       // 0x47a1e0: the angle is wrapped into 0 .. 2 pi
        const float twoPi = 6.2831853f;
        a = std::fmod(a, twoPi);
        if (a < 0) a += twoPi;
        o->spriteAngle = a;
    } else if (what == 1) { o->pivotOffX = a; o->pivotOffY = b; }
    else o->textureScale = a;
}
void PhysicsWorld::SetObjectScale(const std::string& n, float sx, float sy) {
    PhysObject* o = Find(n);
    if (!o) return;
    o->scaled = true; o->scaleX = sx; o->scaleY = sy; o->wobDX = o->wobDY = 0;
}
bool PhysicsWorld::GetObjectScale(const std::string& n, float& sx, float& sy) const {
    PhysObject* o = Find(n);
    if (!o) return false;
    sx = o->scaleX; sy = o->scaleY;
    return true;
}
void PhysicsWorld::SetSpeedCap(const std::string& n, float speed, float vx, float vy) {
    PhysObject* o = Find(n);
    if (!o) return;
    if (o->pbody) o->pbody->SetMaxSpeed(speed > 0 ? speed : 0);   // the solver uses it instead of setMaxTranslation for this body
    o->capSpeed = speed > 0 ? speed : 0; o->capVx = vx > 0 ? vx : 0; o->capVy = vy > 0 ? vy : 0;
}
bool PhysicsWorld::GetSpeedCap(const std::string& n, float& speed, float& vx, float& vy) const {
    PhysObject* o = Find(n);
    if (!o) return false;
    speed = o->capSpeed; vx = o->capVx; vy = o->capVy;
    return true;
}
void PhysicsWorld::ApplySpeedCaps() {
    for (const auto& o : objects_) {
        if (!o->pbody || (o->capSpeed <= 0 && o->capVx <= 0 && o->capVy <= 0) || o->pbody->IsStatic() || !o->pbody->IsAwake()) continue;
        float vx = o->pbody->VelX(), vy = o->pbody->VelY(), nx = vx, ny = vy;
        if (o->capVx > 0) nx = std::max(-o->capVx, std::min(o->capVx, nx));
        if (o->capVy > 0) ny = std::max(-o->capVy, std::min(o->capVy, ny));
        if (o->capSpeed > 0) { float sp = std::sqrt(nx * nx + ny * ny); if (sp > o->capSpeed) { float q = o->capSpeed / sp; nx *= q; ny *= q; } }
        if (nx != vx || ny != vy) o->pbody->SetLinearVelocity(nx, ny);
    }
}
std::vector<std::string> PhysicsWorld::TouchingObjects(const std::string& n) const {
    std::vector<std::string> names;
    PhysObject* o = Find(n);
    if (!o || !o->pbody) return names;
    std::vector<PhysObject*> list;
    o->pbody->Touching(list);
    for (PhysObject* p : list) if (p && p != o && std::find(names.begin(), names.end(), p->name) == names.end()) names.push_back(p->name);
    return names;
}
void PhysicsWorld::SetObjectAlpha(const std::string& n, float a) {
    PhysObject* o = Find(n);
    if (o) o->alpha = a < 0 ? 0 : (a > 1 ? 1 : a);
}
float PhysicsWorld::ObjectAlpha(const std::string& n) const {
    PhysObject* o = Find(n);
    return o ? o->alpha : -1.0f;
}
void PhysicsWorld::SetObjectZOrder(const std::string& n, float z) {
    PhysObject* o = Find(n);
    if (o) { o->zOrder = z; o->zSet = true; }
}
float PhysicsWorld::ObjectZOrder(const std::string& n) const {
    PhysObject* o = Find(n);
    return o ? o->zOrder : -1e9f;
}
// front: one above the highest z, and at least 5 so that the object is in the group that is drawn last in every game;
// back: one below the lowest z, which makes it the first of its group
float PhysicsWorld::MoveObjectZ(const std::string& n, bool front) {
    PhysObject* o = Find(n);
    if (!o) return -1e9f;
    float hi = -1e9f, lo = 1e9f;
    for (auto& p : objects_) {
        if (p.get() == o) continue;
        hi = std::max(hi, p->zOrder);
        lo = std::min(lo, p->zOrder);
    }
    if (hi < lo) { hi = lo = o->zOrder; }                       // the only object
    o->zOrder = front ? std::max(hi + 1.0f, 5.0f) : lo - 1.0f;
    o->zSet = true;
    return o->zOrder;
}
void PhysicsWorld::SetColliderRule(int a, int b, bool collide) {
    if (a < 0 || b < 0 || a >= kColliderTypes || b >= kColliderTypes) return;
    colliderRules_.pair[a][b] = colliderRules_.pair[b][a] = collide;
}
bool PhysicsWorld::ColliderRule(int a, int b) const {
    return a >= 0 && b >= 0 && a < kColliderTypes && b < kColliderTypes && colliderRules_.pair[a][b];
}

void PhysicsWorld::SetCollisionEnabled(const std::string& n, bool on) {
    PhysObject* o = Find(n);
    if (!o) return;
    o->collision = on;
    o->pbody->SetSensor(!on);
}

void PhysicsWorld::RemoveJointsFromObject(const std::string& n) {
    for (size_t i = 0; i < links_.size();) {
        if (links_[i].end1 == n || links_[i].end2 == n) links_.erase(links_.begin() + i); else i++;
    }
    std::vector<std::string> names;
    for (auto& j : joints_)
        if (j->end1 == n || j->end2 == n) names.push_back(j->name);
    for (const std::string& name : names) DestroyJoint(name);
}

bool PhysicsWorld::HasJoints(const std::string& n) const {
    for (const auto& j : joints_)
        if (j->end1 == n || j->end2 == n) return true;
    for (const Link& l : links_)
        if (l.end1 == n || l.end2 == n) return true;
    return false;
}

std::vector<std::string> PhysicsWorld::IntersectingObjects(float x, float y, float left, float right, float down, float up) const {
    std::vector<std::string> out;
    float x0 = x - left, x1 = x + right, y0 = y - down, y1 = y + up;
    if (y0 > y1) std::swap(y0, y1);
    for (const auto& o : objects_) {
        float bx0, by0, bx1, by1;
        if (!o->pbody->Bounds(bx0, by0, bx1, by1)) continue;
        if (bx1 < x0 || bx0 > x1 || by1 < y0 || by0 > y1) continue;
        out.push_back(o->name);
    }
    return out;
}

// ---- (4.9.2) the exe's object map (see ExeNameMap in physics_world.h)

PhysicsWorld::ExeNameMap::~ExeNameMap() {
    for (Node& s : slots) for (Node* n = s.next; n;) { Node* next = n->next; delete n; n = next; }
}

// 0x41dbe5: h = h * 31 + c over the name's (signed) characters, the sign bit cleared, modulo the capacity
int PhysicsWorld::ExeNameMap::Index(const std::string& name, int cap) {
    uint32_t h = 0;
    for (char c : name) h = h * 31u + (uint32_t)(int32_t)(signed char)c;
    return (int)((h & 0x7fffffffu) % (uint32_t)cap);
}

// 0x41db80: the entry with this name, or the last emptied entry on its chain, or a new one linked in after the first
PhysicsWorld::ExeNameMap::Node* PhysicsWorld::ExeNameMap::Place(std::vector<Node>& in, const std::string& name) {
    Node* head = &in[Index(name, (int)in.size())];
    Node* empty = nullptr;
    for (Node* n = head; n; n = n->next) {
        if (!n->used) empty = n;
        else if (n->name == name) return n;
    }
    if (!empty) { empty = new Node; empty->next = head->next; head->next = empty; }
    empty->name = name;
    return empty;
}

void PhysicsWorld::ExeNameMap::Insert(const std::string& name) {
    if (used + 1 >= threshold) {     // 0x41da70: the next size, rehashed entry by entry in array order
        static const int kPrimes[13] = {37, 67, 131, 257, 521, 1031, 2053, 4099, 8209, 16411, 32771, 65543, 129403};
        const int cap = (int)slots.size();
        int next = (cap + 0x1f97b) | 1;
        for (int p : kPrimes) if (p > cap) { next = p; break; }
        std::vector<Node> grown(next);
        for (Node& s : slots)
            for (Node* n = &s; n;) {
                Node* after = n->next;
                if (n->used) Place(grown, n->name)->used = true;
                if (n != &s) delete n;
                n = after;
            }
        slots.swap(grown);
        threshold = (int)(0.75f * (float)next);
    }
    Node* n = Place(slots, name);
    if (!n->used) { n->used = true; used++; }
}

// 0x417890: an entry in the array is only emptied, one hanging off it is unlinked and freed
void PhysicsWorld::ExeNameMap::Remove(const std::string& name) {
    if (slots.empty()) return;
    Node* head = &slots[Index(name, (int)slots.size())];
    Node* prev = nullptr;
    for (Node* n = head; n;) {
        Node* after = n->next;
        if (n->used && n->name == name) {
            n->used = false; n->name.clear(); used--;
            if (n != head) { prev->next = after; delete n; n = prev; }
        }
        prev = n;
        n = after;
    }
}

// 0x417a10: every entry emptied; the array and the chains stay
void PhysicsWorld::ExeNameMap::Empty() {
    for (Node& s : slots) for (Node* n = &s; n; n = n->next) if (n->used) { n->used = false; n->name.clear(); used--; }
}

// 0x41d570: the array in order, each entry followed by its chain
std::vector<std::string> PhysicsWorld::ExeNameMap::Order() const {
    std::vector<std::string> out;
    for (const Node& s : slots) for (const Node* n = &s; n; n = n->next) if (n->used) out.push_back(n->name);
    return out;
}

}  // namespace ab
