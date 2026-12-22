// The player's fire control (.claude/docs/avionics.md "The fire control", "The radar and the EOS", "The aim modes"):
// the master modes but НАВ, the radar's and the EOS's modes with their contacts and the lock, the ground radar's point,
// the weapon chosen, the aim modes and the trigger up to the choice of the station. The player's aircraft runs its step
// from its update in every master mode but НАВ (.claude/docs/flight-model.md "The step").
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "sim/ObjectHold.h"

#include <array>
#include <cstddef>

namespace reborn::data
{
struct WeaponType;
}

namespace reborn::sim
{

class World;
class PlayerAircraft;

class FireControl
{
public:
    enum Flag : uint16_t
    {
        kRadarOn = 0x4,         // the radar holds the target (or the ground radar its object)
        kGunMode = 0x8,         // C: the gun before the other weapons
        kRadarSearching = 0x10, // I: the radar radiates (the HUD's И)
        kEosOn = 0x20,          // the EOS holds the target
        kEosSearching = 0x40,   // O: the EOS looks (Т)
        kRipple = 0x80,         // Ctrl+V: every neighbouring station with the same bomb or rockets at once
        kSensorOn = 0x24,
        kSearching = 0x50,
    };
    enum RadarMode : uint8_t
    {
        kRadarOff = 0,
        kRadarSearch = 1,       // ДВБ
        kRadarCloseCombat = 2,  // БВБ, ШЛЕМ
        kRadarTrack = 3,        // a target locked
        kRadarGroundStart = 4,  // ЗЕМЛЯ
        kRadarGroundCursor = 5, // the cursor over the ground
        kRadarGroundLocked = 6, // a point of the ground held
    };
    enum AimMode : uint8_t
    {
        kAimNothing = 0,
        kAimMissile = 1,       // an air-to-air missile at the sensors' target
        kAimSeeker = 2,        // an infrared missile whose own seeker finds the target
        kAimTvMissile = 3,     // a ground missile whose seeker the pilot steers
        kAimAntiRadar = 4,     // a missile at a radar the radar warning hears
        kAimRadarMissile = 5,  // a missile at the ground radar's object
        kAimGunAir = 6,        // the gun outside ЗЕМЛЯ
        kAimGunGround = 7,     // the gun and the rockets in ЗЕМЛЯ
        kAimBombs = 8,         // the bombs' impact point
        kAimBombsAtPoint = 9,  // the bombs at a point laid down
        kAimGuidedBomb = 10,   // the KAB
        kAimCleared = 11,      // nothing chosen: cleared at the next step
    };
    static constexpr size_t kMaxContacts = 10;

    struct Contact
    {
        ObjectHold object;
        int16_t blipY = 0; // the radar's: the distance >> 8; the EOS's: the elevation in the scan
        int16_t blipX = 0; // the azimuth in the scan
    };

    // The state: nothing ready or selected, both sensors off, no aim point, the radar mode 2, the aim mode 11 (the
    // aircraft placed; the master-mode button in НАВ).
    void reset(World& world);
    // The step (1/16 s) in every master mode but НАВ: the HUD's symbols cleared, the radar mode's step, the aim mode's,
    // the contact key to the view in the close-combat mode, the trigger.
    void step(World& world);

    // The master mode entered (world.keys.masterMode): the sensors off, its radar mode and its first weapon.
    void enterMasterMode(World& world);
    // The master mode's first weapon a station has (the gun in the gun mode), and its aim mode.
    void selectDefault(World& world);
    // The "next" button: the next weapon that fits the master mode.
    void nextWeapon(World& world);
    // The aim mode of the weapon chosen in the master mode, the last aim cleared.
    void setAimMode(World& world);

    // The sensors let go: the radar, the EOS; with the other one off too the lock is lost.
    void radarOff(World& world);
    void eosOff(World& world);
    void clearContacts(World& world);

    // The pilot's keys (PlayerAircraft::command): I, O, C, V, Ctrl+I.
    void radarKey(World& world);
    void eosKey(World& world);
    void gunModeKey(World& world);
    void rippleKey()
    {
        flags = static_cast<uint16_t>(flags ^ kRipple);
    }
    void centreCursor(World& world);
    // After each of the cockpit's keys: the ground radar's step within 0..2, at 2 in ЗЕМЛЯ the cursor in the middle.
    void limitGroundStep(int16_t masterMode);
    // The gear lowered outside НАВ: nothing selected or ready, the radar's lock off (not its contacts).
    void gearLowered();
    // The stores jettisoned: the stations that went (a bit each) and their rounds off the selection.
    void storesJettisoned(uint32_t stations, int16_t gone);

    // The ground radar's point as body angles (the radar screen's picture computes them; in the cursor's mode also the
    // point where the cursor's ray meets the ground).
    void groundPointAngles(World& world);
    // What the radar screen's picture leaves the steps: the point's angles while the ground radar searches. (The
    // original does it only at the pictures that draw the screen; here at every one: avionics.md "What the picture
    // writes".)
    void radarScreenPicture(World& world);

    // The parts, also for the tests.
    // A station chosen (-1 or one without a weapon: none): every station with its weapon and rounds selected, ready but
    // for a missile. The selected stations.
    uint16_t selectStation(World& world, int32_t station);
    // The first station of a weapon's kind (a kind with no low bits: its family). The selected stations.
    uint16_t selectKind(World& world, uint16_t kind);
    // The next station whose weapon no earlier one has; false when none is found in a round.
    bool nextStation(World& world);
    // The direction and the distance to an object from the player.
    void directionTo(const World& world, const SimObject& object);
    // The direction as body angles, its cosine off the nose; as angles of the level frame along the heading.
    void bodyAngles(const World& world);
    void levelAngles(const World& world);
    // The seeker's axis from its azimuth and elevation.
    void seekerAxisFromAngles(const World& world);
    // The slant range to the ground along the nose.
    void groundRangeAhead(const World& world);
    void radarStep(World& world);
    void aimStep(World& world);
    // A missile's zone against its target: false when it is outside the range or the launch's cone.
    bool missileZone(World& world, const SimObject& target);
    // Where the seeker's axis meets the ground; the seeker steered; the aim point followed.
    void projectAimPoint(World& world);
    bool steerSeeker(World& world);
    bool trackAimPoint(World& world);

    uint16_t flags = 0;
    int16_t contactCount = 0;
    int16_t currentContact = 0;
    std::array<Contact, kMaxContacts> contacts{};
    ObjectHold target;       // the lock
    ObjectHold groundTarget; // the aim point's object
    uint32_t scanClock = 0;
    core::fixed::Vector3s direction{}; // to the target, the last object looked at, or the aim point
    int32_t distance = 0;
    int16_t closingSpeed = 0;
    int16_t minRange = 0; // the weapon's zone, distance >> 8
    int16_t maxRange = 0;
    int16_t aspect = 0;
    int16_t offNose = 0; // the cosine of the direction off the nose
    int16_t crossingRate = 0;
    int16_t azimuth = 0; // the direction in the body's axes; a steered seeker's
    int16_t elevation = 0;
    int16_t zoneAzimuth = 0; // the target's place in the search zone, 0x4000 its edge
    int16_t zoneElevation = 0;
    int16_t markAzimuth = 0; // the HUD's aim mark
    int16_t markElevation = 0;
    int16_t aimMarkX = 0; // the gun's and the bombs' mark
    int16_t aimMarkY = 0;
    int32_t flightTime = 0; // 1/16 s
    int16_t canFire = 0;
    uint32_t lastShotClock = 0;
    int16_t targetFilter = 0; // the kind flags the seeker looks for
    int16_t groundStep = 0;   // the ground radar's: 0 the point locked, 1 the wide cursor, 2 the cursor in the middle
    int16_t pointSeen = 0;
    core::fixed::Vector3i point{}; // the ground radar's
    int16_t cursorX = 0;           // the radar's cursor
    int16_t cursorY = 0;
    int16_t pointAzimuth = 0; // the ground point in the body's axes
    int16_t pointElevation = 0;
    int16_t lineOfSight = 0;
    int16_t seekerLimit = 0; // the highest elevation the seeker is steered to
    core::fixed::Vector3s seekerAxis{};
    core::fixed::Vector3i aimPoint{};
    int16_t rounds = 0; // what the selection still fires
    uint16_t readyStations = 0;
    uint16_t selectedStations = 0;
    uint8_t radarMode = kRadarOff;
    uint8_t aimMode = kAimNothing;
    // The bombs at a point could fire in the step before (the original never clears it but there).
    int16_t couldFire = 0;

private:
    void sensorsOff(World& world);

    // The radar modes (FireControlRadar.cpp).
    void search(World& world);
    void track(World& world);
    void closeCombat(World& world);
    void groundStart(World& world);
    void groundCursor(World& world);
    void groundLocked(World& world);
    bool radarSees(World& world, const SimObject& object, int32_t tilt, int16_t& blipX, int16_t& blipY);
    bool eosSees(World& world, const SimObject& object, int16_t& blipX, int16_t& blipY);
    void trackByRadar(World& world);

    // The aim modes (FireControlAim.cpp).
    void aimCleared();
    void aimMissile(World& world, const data::WeaponType& weapon);
    void aimSeeker(World& world, const data::WeaponType& weapon);
    void aimTvMissile(World& world, const data::WeaponType& weapon);
    void aimAntiRadar(World& world, const data::WeaponType& weapon);
    void aimRadarMissile(World& world, const data::WeaponType& weapon);
    void aimGunAir(World& world, const data::WeaponType& weapon);
    void aimGunGround(World& world, const data::WeaponType& weapon);
    void aimBombs(World& world, const data::WeaponType& weapon);
    void aimBombsAtPoint(World& world, const data::WeaponType& weapon);
    void aimGuidedBomb(World& world, const data::WeaponType& weapon);

    // The trigger (FireControl.cpp).
    void trigger(World& world);
    void dropFrom(World& world, int32_t station, SimObject* at);
    void toggleSpent(World& world, int32_t station);
};

} // namespace reborn::sim
