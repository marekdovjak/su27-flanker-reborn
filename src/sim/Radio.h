// The wingmen's radio (.claude/docs/ai.md "The player's orders, the radio and the tail gunner"): three places for the
// members of the player's flight, the call each says and how long it is shown. The simulation fills it; the picture
// shows each place's call by its text, read from the player's FSIM.LBB (data's OverlayTables::radioTexts).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::sim
{

class Aircraft;
class World;

// What a wingman says: the index of its text among the radio's texts. A lower one wins over a higher one still shown.
enum RadioCall : uint8_t
{
    kCallLaunchSeen = 0x0,     // a launch at it
    kCallNoWeapons = 0x1,      // (never said)
    kCallEjecting = 0x2,       // it is destroyed
    kCallHit = 0x3,            // a hit on it
    kCallRejoining = 0x4,      // it rejoins the formation
    kCallLetGo = 0x5,          // it is let go from the formation
    kCallLowFuel = 0x6,        // its fuel runs out
    kCallYes = 0x7,            // an order taken
    kCallNo = 0x8,             // an order refused
    kCallGun = 0x9,            // its gun fires
    kCallGuidedAway = 0xA,     // a guided body launched
    kCallRocketsAway = 0xB,    // rockets fired
    kCallDropAway = 0xC,       // drop bodies released
    kCallHelp = 0xD,           // (never said)
    kCallLockedByAir = 0xE,    // an aircraft's radar locks it
    kCallLockedByGround = 0xF, // a ground radar locks it
    kCallSighted = 0x10,       // an enemy's sensor tracks it
};
inline constexpr size_t kRadioCalls = 17;

class WingmenRadio
{
public:
    static constexpr size_t kPlaces = 3;
    static constexpr int32_t kShown = 0x50; // the steps a call is shown

    struct Place
    {
        uint8_t member = 0; // the wingman's number in its flight + 1; 0: a free place
        uint8_t call = 0;   // RadioCall
        int32_t timer = 0;  // the steps the call is still shown
    };

    // A member gets the first free place unless it has one (three at most; a number + 1 of 256 takes a place as 0:
    // the original's byte); member 0 ends the radio's time instead.
    void addMember(uint32_t member);
    // The member's place (the first of its whose call is no longer shown or is not lower than this one) shows `call`
    // for kShown steps, and the radio with it; nothing when it has no place.
    void say(uint32_t member, uint8_t call);
    // A step less for the radio and its places while it shows anything.
    void tick();
    // The call a place shows; -1 when the radio or the place shows none.
    int32_t shown(size_t place) const;

    int32_t timer = 0; // the steps the radio still shows anything; 0 also as it is closed (an ejection)
    std::array<Place, kPlaces> places{};
};

// An aircraft that can lead (kFlightCanLead) and whose top leader is the player gets a place on the radio (its number +
// 1).
void radioJoin(World& world, Aircraft& aircraft);
// An aircraft whose top leader is the player says `call` on the radio.
void radioSay(World& world, Aircraft& aircraft, uint8_t call);

} // namespace reborn::sim
