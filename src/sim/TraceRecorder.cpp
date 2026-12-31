#include "sim/TraceRecorder.h"

#include "data/TraceKeys.h"

#include <array>
#include <type_traits>

namespace reborn::sim
{

using data::TraceFieldSpec;
using data::TraceType;

namespace
{
// The step fields, in this order: the clock and the generators, the player's (trace.md "The player's fields"), the
// sides' contacts, the master mode and the navigation, the player's decoys, the still objects and the map's hits and
// craters, the fire control (the HUD's symbols, the navigation's too, among its fields), the weapon chosen and the
// player's jamming.
// The last, time.ms, only in a run whose split the clock gives.
constexpr std::array<TraceFieldSpec, 228> kStepFields{{
    {"split", TraceType::U8},
    {"clock", TraceType::U32},
    {"random.sim", TraceType::U32},
    {"random.clouds", TraceType::U32},
    {"player.regime", TraceType::I32},
    {"player.slow_step_in", TraceType::I32},
    {"player.alpha", TraceType::I16},
    {"player.alpha.target", TraceType::I32},
    {"player.alpha.rate", TraceType::I32},
    {"player.beta", TraceType::I16},
    {"player.beta.target", TraceType::I32},
    {"player.beta.delta", TraceType::I32},
    {"player.rates.x", TraceType::I16},
    {"player.rates.y", TraceType::I16},
    {"player.rates.z", TraceType::I16},
    {"player.cobra.phase", TraceType::I32},
    {"player.speed.fine", TraceType::I32},
    {"player.mach", TraceType::I16},
    {"player.altitude.smoothed", TraceType::I32},
    {"player.air.density", TraceType::I32},
    {"player.pressure", TraceType::I32},
    {"player.pressure.per_mass", TraceType::I32},
    {"player.wind.x", TraceType::I16},
    {"player.wind.y", TraceType::I16},
    {"player.wind.z", TraceType::I16},
    {"player.turbulence", TraceType::I32},
    {"player.thrust", TraceType::I32},
    {"player.accel.x", TraceType::I16},
    {"player.accel.y", TraceType::I16},
    {"player.accel.z", TraceType::I16},
    {"player.aero.lift_slope", TraceType::I32},
    {"player.aero.pitch_stability", TraceType::I32},
    {"player.aero.pitch_moment", TraceType::I32},
    {"player.aero.zero_lift_alpha", TraceType::I32},
    {"player.aero.zero_lift_drag", TraceType::I32},
    {"player.aero.induced_drag", TraceType::I32},
    {"player.aero.stores_drag", TraceType::I32},
    {"player.aero.roll_gain", TraceType::I32},
    {"player.aero.alpha_limit", TraceType::I32},
    {"player.leading_edge", TraceType::I32},
    {"player.leading_edge.target", TraceType::I32},
    {"player.mass.fine", TraceType::I32},
    {"player.mass.empty_ratio", TraceType::I32},
    {"player.fuel", TraceType::I32},
    {"player.engine.left.state", TraceType::U8},
    {"player.engine.left.rpm", TraceType::I32},
    {"player.engine.left.thrust", TraceType::I32},
    {"player.engine.left.temperature", TraceType::I32},
    {"player.engine.left.spinning", TraceType::I16},
    {"player.engine.left.burnt", TraceType::I16},
    {"player.engine.right.state", TraceType::U8},
    {"player.engine.right.rpm", TraceType::I32},
    {"player.engine.right.thrust", TraceType::I32},
    {"player.engine.right.temperature", TraceType::I32},
    {"player.engine.right.spinning", TraceType::I16},
    {"player.engine.right.burnt", TraceType::I16},
    {"player.engine.max_thrust", TraceType::I32},
    {"player.engine.afterburner_thrust", TraceType::I32},
    {"player.input.pitch", TraceType::I16},
    {"player.input.roll", TraceType::I16},
    {"player.input.rudder", TraceType::I16},
    {"player.input.throttle", TraceType::I16},
    {"player.input.trim.pitch", TraceType::I16},
    {"player.input.trim.roll", TraceType::I16},
    {"player.input.trim.rudder", TraceType::I16},
    {"player.input.pitch_step", TraceType::I16},
    {"player.controls.pitch", TraceType::I16},
    {"player.controls.roll", TraceType::I16},
    {"player.controls.rudder", TraceType::I16},
    {"player.controls.throttle", TraceType::I16},
    {"player.autopilot.modes", TraceType::U16},
    {"player.autopilot.active", TraceType::U16},
    {"player.autopilot.trim.pitch", TraceType::I16},
    {"player.autopilot.trim.roll", TraceType::I16},
    {"player.autopilot.trim.rudder", TraceType::I16},
    {"player.autopilot.trim.throttle", TraceType::I16},
    {"player.autopilot.gain.bank", TraceType::I16},
    {"player.autopilot.gain.pitch", TraceType::I16},
    {"player.autopilot.target.pitch", TraceType::I16},
    {"player.autopilot.target.bank", TraceType::I16},
    {"player.autopilot.target.altitude", TraceType::I32},
    {"player.switches.on", TraceType::U16},
    {"player.switches.moving", TraceType::U16},
    {"player.switches.clock", TraceType::I32},
    {"player.switches.travel.gear", TraceType::I16},
    {"player.switches.travel.flaps", TraceType::I16},
    {"player.switches.travel.airbrake", TraceType::I16},
    {"player.switches.travel.chute", TraceType::I16},
    {"player.switches.travel.part4", TraceType::I16},
    {"player.switches.travel.afterburner", TraceType::I16},
    {"player.switches.travel.part6", TraceType::I16},
    {"player.switches.drag", TraceType::I32},
    {"player.switches.lift", TraceType::I32},
    {"player.switches.pitch_moment", TraceType::I32},
    {"player.switches.wheel_brake", TraceType::I32},
    {"player.lamps", TraceType::U32},
    {"player.failures", TraceType::U32},
    {"player.cockpit", TraceType::U16},
    {"player.ground.height", TraceType::I32},
    {"player.ground.above", TraceType::I32},
    {"player.ground.check_in", TraceType::I32},
    {"player.fm.position.x", TraceType::I32},
    {"player.fm.position.y", TraceType::I32},
    {"player.fm.position.z", TraceType::I32},
    {"player.fm.step.x", TraceType::I16},
    {"player.fm.step.y", TraceType::I16},
    {"player.fm.step.z", TraceType::I16},
    {"player.fm.old_position.x", TraceType::I32},
    {"player.fm.old_position.y", TraceType::I32},
    {"player.fm.old_position.z", TraceType::I32},
    {"player.path.fine.axis0.x", TraceType::I32},
    {"player.path.fine.axis0.y", TraceType::I32},
    {"player.path.fine.axis0.z", TraceType::I32},
    {"player.path.fine.axis1.x", TraceType::I32},
    {"player.path.fine.axis1.y", TraceType::I32},
    {"player.path.fine.axis1.z", TraceType::I32},
    {"player.path.fine.axis2.x", TraceType::I32},
    {"player.path.fine.axis2.y", TraceType::I32},
    {"player.path.fine.axis2.z", TraceType::I32},
    {"player.path.axis0.x", TraceType::I16},
    {"player.path.axis0.y", TraceType::I16},
    {"player.path.axis0.z", TraceType::I16},
    {"player.path.axis1.x", TraceType::I16},
    {"player.path.axis1.y", TraceType::I16},
    {"player.path.axis1.z", TraceType::I16},
    {"player.path.axis2.x", TraceType::I16},
    {"player.path.axis2.y", TraceType::I16},
    {"player.path.axis2.z", TraceType::I16},
    // The sides' contacts (sim.md "The sides' contacts"), the eight sides' places.
    {"contacts.0.count", TraceType::I32},
    {"contacts.0.hash", TraceType::U32},
    {"contacts.1.count", TraceType::I32},
    {"contacts.1.hash", TraceType::U32},
    {"contacts.2.count", TraceType::I32},
    {"contacts.2.hash", TraceType::U32},
    {"contacts.3.count", TraceType::I32},
    {"contacts.3.hash", TraceType::U32},
    {"contacts.4.count", TraceType::I32},
    {"contacts.4.hash", TraceType::U32},
    {"contacts.5.count", TraceType::I32},
    {"contacts.5.hash", TraceType::U32},
    {"contacts.6.count", TraceType::I32},
    {"contacts.6.hash", TraceType::U32},
    {"contacts.7.count", TraceType::I32},
    {"contacts.7.hash", TraceType::U32},
    // The master mode and the navigation (avionics.md "The navigation").
    {"fc.master_mode", TraceType::I32},
    {"nav.mode", TraceType::I32},
    {"nav.landing_phase", TraceType::U8},
    {"nav.airfield", TraceType::I16},
    {"nav.leg_course", TraceType::U16},
    {"nav.director.bank", TraceType::I16},
    {"nav.director.pitch", TraceType::I16},
    {"nav.wanted.speed", TraceType::I16},
    {"nav.wanted.altitude_m", TraceType::I16},
    {"nav.wanted.course", TraceType::U16},
    {"nav.wanted.altitude", TraceType::I32},
    {"nav.altitude_error", TraceType::I32},
    {"nav.distance", TraceType::I32},
    {"nav.course_error", TraceType::I16},
    {"nav.localizer", TraceType::I16},
    {"nav.glide_path", TraceType::I16},
    {"nav.lateral", TraceType::I32},
    {"nav.flare_timer", TraceType::I32},
    // The player's decoys (trace.md "The avionics' and the weapons' fields").
    {"player.decoys.count", TraceType::I32},
    {"player.decoys.next_clock", TraceType::I32},
    // The still objects, the hits and the craters the map keeps.
    {"still.count", TraceType::I32},
    {"still.hash", TraceType::U32},
    {"map.hits.count", TraceType::I32},
    {"map.hits.hash", TraceType::U32},
    {"map.craters.count", TraceType::I32},
    {"map.craters.hash", TraceType::U32},
    // The fire control, the weapon chosen, the jamming.
    {"fc.flags", TraceType::U16},
    {"fc.radar_mode", TraceType::U8},
    {"fc.aim_mode", TraceType::U8},
    {"fc.contact_count", TraceType::I16},
    {"fc.current_contact", TraceType::I16},
    {"fc.contacts.hash", TraceType::U32},
    {"fc.target", TraceType::U16},
    {"fc.ground_target", TraceType::U16},
    {"fc.scan_clock", TraceType::U32},
    {"fc.last_shot_clock", TraceType::U32},
    {"fc.direction.x", TraceType::I16},
    {"fc.direction.y", TraceType::I16},
    {"fc.direction.z", TraceType::I16},
    {"fc.distance", TraceType::I32},
    {"fc.closing_speed", TraceType::I16},
    {"fc.crossing_rate", TraceType::I16},
    {"fc.aspect", TraceType::I16},
    {"fc.off_nose", TraceType::I16},
    {"fc.min_range", TraceType::I16},
    {"fc.max_range", TraceType::I16},
    {"fc.flight_time", TraceType::I32},
    {"fc.can_fire", TraceType::I16},
    {"fc.azimuth", TraceType::I16},
    {"fc.elevation", TraceType::I16},
    {"fc.zone.azimuth", TraceType::I16},
    {"fc.zone.elevation", TraceType::I16},
    {"fc.mark.azimuth", TraceType::I16},
    {"fc.mark.elevation", TraceType::I16},
    {"fc.aim_mark.x", TraceType::I16},
    {"fc.aim_mark.y", TraceType::I16},
    {"fc.look.azimuth", TraceType::I16},
    {"fc.look.elevation", TraceType::I16},
    {"fc.target_filter", TraceType::I16},
    {"fc.ground_step", TraceType::I16},
    {"fc.point_seen", TraceType::I16},
    {"fc.point.x", TraceType::I32},
    {"fc.point.y", TraceType::I32},
    {"fc.point.z", TraceType::I32},
    {"fc.cursor.x", TraceType::I16},
    {"fc.cursor.y", TraceType::I16},
    {"fc.point_angles.azimuth", TraceType::I16},
    {"fc.point_angles.elevation", TraceType::I16},
    {"fc.line_of_sight", TraceType::I16},
    {"fc.seeker_limit", TraceType::I16},
    {"fc.seeker_axis.x", TraceType::I16},
    {"fc.seeker_axis.y", TraceType::I16},
    {"fc.seeker_axis.z", TraceType::I16},
    {"fc.aim_point.x", TraceType::I32},
    {"fc.aim_point.y", TraceType::I32},
    {"fc.aim_point.z", TraceType::I32},
    {"fc.rounds", TraceType::I16},
    {"fc.ready_stations", TraceType::U16},
    {"fc.selected_stations", TraceType::U16},
    {"fc.hud_symbols", TraceType::U32},
    {"player.stations.selected", TraceType::U8},
    {"player.stations.selected_station", TraceType::I16},
    {"player.ecm", TraceType::U8},
    {"time.ms", TraceType::U64},
}};
constexpr size_t kStepFieldsWithoutTime = kStepFields.size() - 1;

// The object fields.
enum ObjectField : size_t
{
    kId,
    kKind,
    kSide,
    kFlags,
    kHealth,
    kPosition,             // 3
    kAxes = kPosition + 3, // 9
    kVelocity = kAxes + 9, // 3
    kSpeed = kVelocity + 3,
    kAircraftVelocity,           // 3
    kAi = kAircraftVelocity + 3, // the AI aircraft's fields (kAiFields), 0 for any other object
    kAiFieldCount = 83,
    kUnitSkill = kAi + kAiFieldCount,
    kUnitSensorCountdown,
    kUnitChannelCountdown,
    kUnitChannelTargets,
    kUnitChannelTarget,
    kUnitMountRounds,
    kUnitMountCountdown,
    kUnitMountTarget,
    kUnitLaunchDelay,
    kTrailFlags,
    kTrailWidthShift,
    kTrailColour,
    kTrailOffset, // 3
    kTrailSteps = kTrailOffset + 3,
    kTrailAge,
    kTrailWidth,
    kTrailObject,
    kTrailHead,
    kTrailPoint, // 3
    kEcm = kTrailPoint + 3,
    kStoresEmptied,
    kStoresHash,
    kWeaponType,
    kWeaponShooter,
    kWeaponCreated,
    kWeaponAge,
    kWeaponLifetime,
    kWeaponFine, // 3
    kWeaponCollisionCountdown = kWeaponFine + 3,
    kWeaponCollisionFlags,
    kWeaponCollisionGroundIn,
    kWeaponCollisionTileObjectsIn,
    kWeaponCollisionObjectsIn,
    kDropState,
    kDropDirection, // 3
    kDropFastest = kDropDirection + 3,
    kDropNoseTurn,
    kDropDeceleration,
    kDropLevelSpeed,
    kDropLevelSteps,
    kDropReleaseX,
    kDropReleaseZ,
    kGuidedState,
    kGuidedTarget,
    kGuidedOwner,
    kGuidedDistance,
    kGuidedHoldHeight,
    kGuidedTerrainIn,
    kGuidedMotor,
    kEffectAge,
    kEffectLifetime,
    kEffectScale,
    kEffectDrag,
    kEffectFine, // 3
    kPlumeObject = kEffectFine + 3,
    kPlumeSize,
    kPlumeAge,
    kObjectFieldCount,
};

constexpr std::array<TraceFieldSpec, kObjectFieldCount> kObjectFields{{
    {"id", TraceType::U16},
    {"kind", TraceType::U32},
    {"side", TraceType::U8},
    {"flags", TraceType::U32},
    {"health", TraceType::I32},
    {"position.x", TraceType::I32},
    {"position.y", TraceType::I32},
    {"position.z", TraceType::I32},
    {"pose.axis0.x", TraceType::I16},
    {"pose.axis0.y", TraceType::I16},
    {"pose.axis0.z", TraceType::I16},
    {"pose.axis1.x", TraceType::I16},
    {"pose.axis1.y", TraceType::I16},
    {"pose.axis1.z", TraceType::I16},
    {"pose.axis2.x", TraceType::I16},
    {"pose.axis2.y", TraceType::I16},
    {"pose.axis2.z", TraceType::I16},
    {"velocity.x", TraceType::I16},
    {"velocity.y", TraceType::I16},
    {"velocity.z", TraceType::I16},
    {"speed", TraceType::I32},
    {"aircraft.velocity.x", TraceType::I16},
    {"aircraft.velocity.y", TraceType::I16},
    {"aircraft.velocity.z", TraceType::I16},
    // The AI aircraft's (trace.md "The other objects' fields"), in setAiValues' order.
    {"ai.mode", TraceType::I32},
    {"ai.mode_step", TraceType::I32},
    {"ai.phase", TraceType::I32},
    {"ai.manoeuvre", TraceType::I32},
    {"ai.turn_step", TraceType::I32},
    {"ai.near_point", TraceType::I32},
    {"ai.waypoint", TraceType::I16},
    {"ai.waypoint_count", TraceType::I16},
    {"ai.leader", TraceType::U16},
    {"ai.join_id", TraceType::I16},
    {"ai.tail_id", TraceType::I16},
    {"ai.target_id", TraceType::I16},
    {"ai.flight_flags", TraceType::U16},
    {"ai.flags", TraceType::U32},
    {"ai.task_mask", TraceType::U32},
    {"ai.skill_shift", TraceType::I32},
    {"ai.reaction_time", TraceType::I32},
    {"ai.alpha", TraceType::I16},
    {"ai.beta", TraceType::I16},
    {"ai.indicated_speed", TraceType::I16},
    {"ai.mach", TraceType::I16},
    {"ai.rates.x", TraceType::I16},
    {"ai.rates.y", TraceType::I16},
    {"ai.rates.z", TraceType::I16},
    {"ai.wanted_rates.x", TraceType::I16},
    {"ai.wanted_rates.y", TraceType::I16},
    {"ai.wanted_rates.z", TraceType::I16},
    {"ai.trim_alpha", TraceType::I32},
    {"ai.wanted_speed", TraceType::I32},
    {"ai.wanted_height", TraceType::I32},
    {"ai.min_speed", TraceType::I32},
    {"ai.max_speed", TraceType::I32},
    {"ai.pitch_limit", TraceType::I32},
    {"ai.pitch_limit_base", TraceType::I32},
    {"ai.accel", TraceType::I32},
    {"ai.fuel", TraceType::I32},
    {"ai.slow_in", TraceType::I32},
    {"ai.terrain_in", TraceType::I32},
    {"ai.to_point.x", TraceType::I16},
    {"ai.to_point.y", TraceType::I16},
    {"ai.to_point.z", TraceType::I16},
    {"ai.wanted_up.x", TraceType::I16},
    {"ai.wanted_up.y", TraceType::I16},
    {"ai.wanted_up.z", TraceType::I16},
    {"ai.start_height", TraceType::I32},
    {"ai.aim_point.x", TraceType::I32},
    {"ai.aim_point.y", TraceType::I32},
    {"ai.aim_point.z", TraceType::I32},
    {"ai.target_distance", TraceType::I32},
    {"ai.final_distance", TraceType::I32},
    {"ai.reaim_in", TraceType::I32},
    {"ai.manoeuvre_time", TraceType::I32},
    {"ai.collision.countdown", TraceType::I16},
    {"ai.collision.flags", TraceType::U8},
    {"ai.collision.ground_in", TraceType::U8},
    {"ai.collision.tile_objects_in", TraceType::U8},
    {"ai.collision.objects_in", TraceType::U8},
    {"ai.switches.on", TraceType::U16},
    {"ai.fine.axis0.x", TraceType::I32},
    {"ai.fine.axis0.y", TraceType::I32},
    {"ai.fine.axis0.z", TraceType::I32},
    {"ai.fine.axis1.x", TraceType::I32},
    {"ai.fine.axis1.y", TraceType::I32},
    {"ai.fine.axis1.z", TraceType::I32},
    {"ai.fine.axis2.x", TraceType::I32},
    {"ai.fine.axis2.y", TraceType::I32},
    {"ai.fine.axis2.z", TraceType::I32},
    {"ai.fine.position.x", TraceType::I32},
    {"ai.fine.position.y", TraceType::I32},
    {"ai.fine.position.z", TraceType::I32},
    {"ai.search_in", TraceType::I32},
    {"ai.radar_in", TraceType::I32},
    {"ai.lock_time", TraceType::I32},
    {"ai.missile_time", TraceType::I32},
    {"ai.decoy_in", TraceType::I32},
    {"ai.shots", TraceType::I32},
    {"ai.target", TraceType::U16},
    {"ai.target2", TraceType::U16},
    {"ai.threat", TraceType::U16},
    {"ai.target_range", TraceType::I32},
    {"ai.range_rate", TraceType::I32},
    {"ai.target_cos", TraceType::I32},
    {"ai.aspect_cos", TraceType::I32},
    // A ground unit's (sim.md "Ground objects and units"; 0 for any other object, and for a part its class has not).
    {"unit.skill", TraceType::I32},
    {"unit.sensor.countdown", TraceType::I32},
    {"unit.channel.countdown", TraceType::I32},
    {"unit.channel.targets", TraceType::I32},
    {"unit.channel.target", TraceType::U16},
    {"unit.mount.rounds", TraceType::I32},
    {"unit.mount.countdown", TraceType::I32},
    {"unit.mount.target", TraceType::U16},
    {"unit.launch_delay", TraceType::I32},
    // A trail's (sim.md "Trails"; 0 for any other object). Its ring's end and its older places are left out: the
    // drawing cuts them (trace.md "The other objects' fields").
    {"trail.flags", TraceType::U8},
    {"trail.width_shift", TraceType::U8},
    {"trail.colour", TraceType::U8},
    {"trail.offset.x", TraceType::I16},
    {"trail.offset.y", TraceType::I16},
    {"trail.offset.z", TraceType::I16},
    {"trail.steps", TraceType::U32},
    {"trail.age", TraceType::U32},
    {"trail.width", TraceType::I32},
    {"trail.object", TraceType::U16},
    {"trail.head", TraceType::I16},
    {"trail.point.x", TraceType::I16},
    {"trail.point.y", TraceType::I16},
    {"trail.point.z", TraceType::I16},
    // Every object's jamming; an aircraft's stations (weapons.md "Stations and their release"; 0 for any other).
    {"ecm", TraceType::U8},
    {"stores.emptied", TraceType::U16},
    {"stores.hash", TraceType::U32},
    // A weapon's in the air (weapons.md "Shells and rockets"; 0 for any other object, and for what its class has not).
    {"weapon.type", TraceType::U8},
    {"weapon.shooter", TraceType::U16},
    {"weapon.created", TraceType::U32},
    {"weapon.age", TraceType::I32},
    {"weapon.lifetime", TraceType::I32},
    {"weapon.fine.x", TraceType::I32},
    {"weapon.fine.y", TraceType::I32},
    {"weapon.fine.z", TraceType::I32},
    {"weapon.collision.countdown", TraceType::I16},
    {"weapon.collision.flags", TraceType::U8},
    {"weapon.collision.ground_in", TraceType::U8},
    {"weapon.collision.tile_objects_in", TraceType::U8},
    {"weapon.collision.objects_in", TraceType::U8},
    // A falling body's (sim/DropBody.h) and a guided one's (sim/GuidedBody.h), by the recordings' names.
    {"bomb.state", TraceType::I16},
    {"bomb.direction.x", TraceType::I16},
    {"bomb.direction.y", TraceType::I16},
    {"bomb.direction.z", TraceType::I16},
    {"bomb.terminal_vy", TraceType::I32},
    {"bomb.pitch_rate", TraceType::I32},
    {"bomb.deceleration", TraceType::I32},
    {"bomb.horizontal_speed", TraceType::I32},
    {"bomb.slow_steps", TraceType::I32},
    {"bomb.release.x", TraceType::I32},
    {"bomb.release.z", TraceType::I32},
    {"missile.state", TraceType::U16},
    {"missile.target", TraceType::U16},
    {"missile.owner", TraceType::U16},
    {"missile.target_distance", TraceType::I32},
    {"missile.hold_height", TraceType::I32},
    {"missile.terrain_in", TraceType::I32},
    {"missile.motor", TraceType::I32},
    // An effect's (weapons.md "Effects"; 0 for any other object).
    {"effect.age", TraceType::I32},
    {"effect.lifetime", TraceType::I32},
    {"effect.scale", TraceType::I32},
    {"effect.drag", TraceType::I32},
    {"effect.fine.x", TraceType::I32},
    {"effect.fine.y", TraceType::I32},
    {"effect.fine.z", TraceType::I32},
    // A smoke plume's (weapons.md "The smoke plume"; 0 for any other object).
    {"plume.object", TraceType::U16},
    {"plume.size", TraceType::I16},
    {"plume.age", TraceType::I32},
}};

// A ground unit's fields: its sensor's, its first fire channel's and weapon mount's, its launch delay.
void setUnitValues(data::TraceRecordValues& o, const World& world, const SimObject& object)
{
    for (size_t i = kUnitSkill; i < kTrailFlags; ++i)
    {
        o.setInt(i, 0);
    }

    const GroundObject* unit = object.groundObject();

    if (unit == nullptr || !unit->isUnit())
    {
        return;
    }

    o.setInt(kUnitSkill, unit->skill);

    if (unit->hasSensor())
    {
        o.setInt(kUnitSensorCountdown, unit->sensor.countdown);
    }

    if (unit->channelCount > 0)
    {
        const UnitChannel& channel = world.unitChannel(unit->firstChannel);

        o.setInt(kUnitChannelCountdown, channel.countdown);
        o.setInt(kUnitChannelTargets, channel.slots);

        // The first slot's alone: 0 while it is free, whatever the others hold.
        if (channel.slots > 0)
        {
            o.setInt(kUnitChannelTarget, channel.targets[0].target.id());
        }
    }

    if (unit->mountCount > 0)
    {
        const UnitMount& mount = world.unitMount(unit->firstMount);

        o.setInt(kUnitMountRounds, mount.rounds);
        o.setInt(kUnitMountCountdown, mount.countdown);
        o.setInt(kUnitMountTarget, mount.target.id());
    }

    if (unit->hasLaunchDelay())
    {
        o.setInt(kUnitLaunchDelay, unit->launchDelay);
    }
}

// FNV-1a (32 bits) over a value's bytes, little-endian.
class ContactsHash
{
public:
    template <typename T>
    void add(T value)
    {
        const auto bits = static_cast<std::make_unsigned_t<T>>(value);

        for (size_t i = 0; i < sizeof(T); ++i)
        {
            hash_ = (hash_ ^ static_cast<uint8_t>(bits >> (8 * i))) * 0x01000193u;
        }
    }

    uint32_t value() const
    {
        return hash_;
    }

private:
    uint32_t hash_ = 0x811C9DC5u;
};

// A side's table: its count (-1 with none) and the hash of its entries in use in their order (0 with none).
void setContactsValues(data::TraceRecordValues& s, size_t& i, const World& world, uint8_t side)
{
    const SideContacts* table = world.contacts.peek(side);

    if (table == nullptr)
    {
        s.setInt(i++, -1);
        s.setInt(i++, 0);

        return;
    }

    ContactsHash hash;

    for (const SideContact& entry : table->entries)
    {
        if (entry.id == 0)
        {
            continue;
        }

        hash.add(entry.id);
        hash.add(entry.seen);
        hash.add(entry.position.x);
        hash.add(entry.position.y);
        hash.add(entry.position.z);
        hash.add(entry.marks);
        hash.add(entry.heading);
    }

    s.setInt(i++, table->count);
    s.setInt(i++, hash.value());
}

// The objects that never step, in their list's order: their count, the hash of what a hit changes of them.
void setStillValues(data::TraceRecordValues& s, size_t& i, const World& world)
{
    int32_t count = 0;
    ContactsHash hash;

    for (const SimObject* object = world.objects.firstStill(); object != nullptr; object = object->next())
    {
        ++count;
        hash.add(object->id);
        hash.add(object->kind);
        hash.add(object->flags);
        hash.add(object->health);
    }

    s.setInt(i++, count);
    s.setInt(i++, hash.value());
}

// The hits and the craters the map keeps, the newest first: their count and hash.
void setMapValues(data::TraceRecordValues& s, size_t& i, const HitStore* store)
{
    const size_t hits = store != nullptr ? store->mapHitCount : 0;
    ContactsHash hitsHash;

    for (size_t n = hits; n-- > 0;)
    {
        const MapHit& hit = store->mapHits[n];

        hitsHash.add(hit.position.x);
        hitsHash.add(hit.position.y);
        hitsHash.add(hit.position.z);
        hitsHash.add(hit.damage);
        hitsHash.add(hit.radius);
        hitsHash.add(hit.clock);
    }

    s.setInt(i++, static_cast<int64_t>(hits));
    s.setInt(i++, hitsHash.value());

    const size_t craters = store != nullptr ? store->craterCount : 0;
    ContactsHash cratersHash;

    for (size_t n = craters; n-- > 0;)
    {
        const Crater& crater = store->craters[n];

        cratersHash.add(crater.kind);
        cratersHash.add(crater.position.x);
        cratersHash.add(crater.position.y);
        cratersHash.add(crater.position.z);
        cratersHash.add(crater.clock);
    }

    s.setInt(i++, static_cast<int64_t>(craters));
    s.setInt(i++, cratersHash.value());
}

// The fire control's contacts in use: each one's id, its blip's y and x.
uint32_t fireContactsHash(const FireControl& f)
{
    ContactsHash hash;

    for (size_t n = 0; n < f.contacts.size() && static_cast<int32_t>(n) < f.contactCount; ++n)
    {
        hash.add(f.contacts[n].object.id());
        hash.add(f.contacts[n].blipY);
        hash.add(f.contacts[n].blipX);
    }

    return hash.value();
}

// The step's values in kStepFields' order.
void setStepValues(data::TraceRecordValues& s, const World& world, bool timeField)
{
    const PlayerAircraft& p = world.player;
    size_t i = 0;

    // The sub-steps the step ran after its objects (the part its frame's time gave, or the one forced).
    s.setInt(i++, world.rates.flightModelSubSteps - world.fmStepsDue);
    s.setInt(i++, world.clock);
    s.setInt(i++, world.random.state());
    s.setInt(i++, world.clouds.state());
    s.setInt(i++, p.regime);
    s.setInt(i++, p.slowStepIn);
    s.setInt(i++, p.alpha);
    s.setInt(i++, p.alphaTarget);
    s.setInt(i++, p.alphaRate);
    s.setInt(i++, p.beta);
    s.setInt(i++, p.betaTarget);
    s.setInt(i++, p.betaDelta);
    s.setInt(i++, p.rates.x);
    s.setInt(i++, p.rates.y);
    s.setInt(i++, p.rates.z);
    s.setInt(i++, p.cobraPhase);
    s.setInt(i++, p.speedFine);
    s.setInt(i++, p.mach);
    s.setInt(i++, p.smoothedAltitude);
    s.setInt(i++, p.airDensity);
    s.setInt(i++, p.dynamicPressure);
    s.setInt(i++, p.pressurePerMass);
    s.setInt(i++, p.wind.x);
    s.setInt(i++, p.wind.y);
    s.setInt(i++, p.wind.z);
    s.setInt(i++, p.turbulence);
    s.setInt(i++, p.thrust);
    s.setInt(i++, p.accel.x);
    s.setInt(i++, p.accel.y);
    s.setInt(i++, p.accel.z);
    s.setInt(i++, p.aero.liftSlope);
    s.setInt(i++, p.aero.pitchStability);
    s.setInt(i++, p.aero.pitchMoment);
    s.setInt(i++, p.aero.zeroLiftAlpha);
    s.setInt(i++, p.aero.zeroLiftDrag);
    s.setInt(i++, p.aero.inducedDrag);
    s.setInt(i++, p.aero.storesDrag);
    s.setInt(i++, p.aero.rollGain);
    s.setInt(i++, p.aero.alphaLimit);
    s.setInt(i++, p.leadingEdge);
    s.setInt(i++, p.leadingEdgeTarget);
    s.setInt(i++, p.massFine);
    s.setInt(i++, p.emptyMassRatio);
    s.setInt(i++, p.engines.fuel);
    s.setInt(i++, static_cast<uint8_t>(p.engines.state[0]));
    s.setInt(i++, p.engines.rpm[0]);
    s.setInt(i++, p.engines.thrust[0]);
    s.setInt(i++, p.engines.temperature[0]);
    s.setInt(i++, p.engines.spinning[0]);
    s.setInt(i++, p.engines.burnt[0]);
    s.setInt(i++, static_cast<uint8_t>(p.engines.state[1]));
    s.setInt(i++, p.engines.rpm[1]);
    s.setInt(i++, p.engines.thrust[1]);
    s.setInt(i++, p.engines.temperature[1]);
    s.setInt(i++, p.engines.spinning[1]);
    s.setInt(i++, p.engines.burnt[1]);
    s.setInt(i++, p.engines.maxThrust);
    s.setInt(i++, p.engines.afterburnerThrust);

    const PlayerInput& input = world.input;

    s.setInt(i++, input.pitch);
    s.setInt(i++, input.roll);
    s.setInt(i++, input.rudder);
    s.setInt(i++, input.throttle);
    s.setInt(i++, input.trimPitch);
    s.setInt(i++, input.trimRoll);
    s.setInt(i++, input.trimRudder);
    s.setInt(i++, input.pitchStep);
    s.setInt(i++, p.controls.pitch);
    s.setInt(i++, p.controls.roll);
    s.setInt(i++, p.controls.rudder);
    s.setInt(i++, p.controls.throttle);
    s.setInt(i++, p.autopilot.modes);
    s.setInt(i++, p.autopilot.active);
    s.setInt(i++, p.autopilot.trimPitch);
    s.setInt(i++, p.autopilot.trimRoll);
    s.setInt(i++, p.autopilot.trimRudder);
    s.setInt(i++, p.autopilot.trimThrottle);
    s.setInt(i++, p.autopilot.bankGain);
    s.setInt(i++, p.autopilot.pitchGain);
    s.setInt(i++, p.autopilot.targetPitch);
    s.setInt(i++, p.autopilot.targetBank);
    s.setInt(i++, p.autopilot.targetAltitude);
    s.setInt(i++, p.switches.on);
    s.setInt(i++, p.switches.moving);
    s.setInt(i++, p.switches.clock);
    s.setInt(i++, p.switches.travel[0]);
    s.setInt(i++, p.switches.travel[1]);
    s.setInt(i++, p.switches.travel[2]);
    s.setInt(i++, p.switches.travel[3]);
    s.setInt(i++, p.switches.travel[4]);
    s.setInt(i++, p.switches.travel[5]);
    s.setInt(i++, p.switches.travel[6]);
    s.setInt(i++, p.switchEffects.drag);
    s.setInt(i++, p.switchEffects.lift);
    s.setInt(i++, p.switchEffects.pitchMoment);
    s.setInt(i++, p.wheelBrake);
    s.setInt(i++, p.lamps);
    s.setInt(i++, p.failures);
    s.setInt(i++, p.cockpit);
    s.setInt(i++, p.groundHeight);
    s.setInt(i++, p.heightAboveGround);
    s.setInt(i++, p.groundCheckIn);
    s.setInt(i++, p.fmPosition.x);
    s.setInt(i++, p.fmPosition.y);
    s.setInt(i++, p.fmPosition.z);
    s.setInt(i++, p.fmStep.x);
    s.setInt(i++, p.fmStep.y);
    s.setInt(i++, p.fmStep.z);
    s.setInt(i++, p.oldPosition.x);
    s.setInt(i++, p.oldPosition.y);
    s.setInt(i++, p.oldPosition.z);
    s.setInt(i++, p.pathFine.axis[0].x);
    s.setInt(i++, p.pathFine.axis[0].y);
    s.setInt(i++, p.pathFine.axis[0].z);
    s.setInt(i++, p.pathFine.axis[1].x);
    s.setInt(i++, p.pathFine.axis[1].y);
    s.setInt(i++, p.pathFine.axis[1].z);
    s.setInt(i++, p.pathFine.axis[2].x);
    s.setInt(i++, p.pathFine.axis[2].y);
    s.setInt(i++, p.pathFine.axis[2].z);
    s.setInt(i++, p.path.axis[0].x);
    s.setInt(i++, p.path.axis[0].y);
    s.setInt(i++, p.path.axis[0].z);
    s.setInt(i++, p.path.axis[1].x);
    s.setInt(i++, p.path.axis[1].y);
    s.setInt(i++, p.path.axis[1].z);
    s.setInt(i++, p.path.axis[2].x);
    s.setInt(i++, p.path.axis[2].y);
    s.setInt(i++, p.path.axis[2].z);

    for (uint8_t side = 0; side < SideContactsTables::kSides; ++side)
    {
        setContactsValues(s, i, world, side);
    }

    const Navigation& n = p.navigation;

    s.setInt(i++, world.keys.masterMode);
    s.setInt(i++, n.mode);
    s.setInt(i++, n.landingPhase);
    s.setInt(i++, n.airfield);
    s.setInt(i++, n.legCourse);
    s.setInt(i++, n.directorBank);
    s.setInt(i++, n.directorPitch);
    s.setInt(i++, n.wantedSpeed);
    s.setInt(i++, n.wantedAltitudeM);
    s.setInt(i++, n.wantedCourse);
    s.setInt(i++, n.wantedAltitude);
    s.setInt(i++, n.altitudeError);
    s.setInt(i++, n.distance);
    s.setInt(i++, n.courseError);
    s.setInt(i++, n.localizer);
    s.setInt(i++, n.glidePath);
    s.setInt(i++, n.lateral);
    s.setInt(i++, n.flareTimer);
    s.setInt(i++, p.decoys.count);
    s.setInt(i++, p.decoys.nextClock);
    setStillValues(s, i, world);
    setMapValues(s, i, world.hitStore);

    const FireControl& f = p.fireControl;

    s.setInt(i++, f.flags);
    s.setInt(i++, f.radarMode);
    s.setInt(i++, f.aimMode);
    s.setInt(i++, f.contactCount);
    s.setInt(i++, f.currentContact);
    s.setInt(i++, fireContactsHash(f));
    s.setInt(i++, f.target.id());
    s.setInt(i++, f.groundTarget.id());
    s.setInt(i++, f.scanClock);
    s.setInt(i++, f.lastShotClock);
    s.setInt(i++, f.direction.x);
    s.setInt(i++, f.direction.y);
    s.setInt(i++, f.direction.z);
    s.setInt(i++, f.distance);
    s.setInt(i++, f.closingSpeed);
    s.setInt(i++, f.crossingRate);
    s.setInt(i++, f.aspect);
    s.setInt(i++, f.offNose);
    s.setInt(i++, f.minRange);
    s.setInt(i++, f.maxRange);
    s.setInt(i++, f.flightTime);
    s.setInt(i++, f.canFire);
    s.setInt(i++, f.azimuth);
    s.setInt(i++, f.elevation);
    s.setInt(i++, f.zoneAzimuth);
    s.setInt(i++, f.zoneElevation);
    s.setInt(i++, f.markAzimuth);
    s.setInt(i++, f.markElevation);
    s.setInt(i++, f.aimMarkX);
    s.setInt(i++, f.aimMarkY);
    s.setInt(i++, world.input.lookAzimuth);
    s.setInt(i++, world.input.lookElevation);
    s.setInt(i++, f.targetFilter);
    s.setInt(i++, f.groundStep);
    s.setInt(i++, f.pointSeen);
    s.setInt(i++, f.point.x);
    s.setInt(i++, f.point.y);
    s.setInt(i++, f.point.z);
    s.setInt(i++, f.cursorX);
    s.setInt(i++, f.cursorY);
    s.setInt(i++, f.pointAzimuth);
    s.setInt(i++, f.pointElevation);
    s.setInt(i++, f.lineOfSight);
    s.setInt(i++, f.seekerLimit);
    s.setInt(i++, f.seekerAxis.x);
    s.setInt(i++, f.seekerAxis.y);
    s.setInt(i++, f.seekerAxis.z);
    s.setInt(i++, f.aimPoint.x);
    s.setInt(i++, f.aimPoint.y);
    s.setInt(i++, f.aimPoint.z);
    s.setInt(i++, f.rounds);
    s.setInt(i++, f.readyStations);
    s.setInt(i++, f.selectedStations);
    s.setInt(i++, p.hudSymbols);
    s.setInt(i++, p.stations.selectedWeapon < 0 ? 0 : p.stations.selectedWeapon);
    s.setInt(i++, p.stations.selectedStation);
    s.setInt(i++, p.ecm);

    if (timeField)
    {
        s.setInt(i++, world.frameClock.timeMs);
    }
}

void setVector(data::TraceRecordValues& values, size_t first, const core::fixed::Vector3i& v)
{
    values.setInt(first, v.x);
    values.setInt(first + 1, v.y);
    values.setInt(first + 2, v.z);
}

void setVector(data::TraceRecordValues& values, size_t first, const core::fixed::Vector3s& v)
{
    values.setInt(first, v.x);
    values.setInt(first + 1, v.y);
    values.setInt(first + 2, v.z);
}

// A trail's fields: its kind, offset, steps, age, width, the object it follows, its newest place; 0 for any other
// object.
void setTrailValues(data::TraceRecordValues& o, const SimObject& object)
{
    for (size_t i = kTrailFlags; i < kEcm; ++i)
    {
        o.setInt(i, 0);
    }

    const Trail* trail = object.trail();

    if (trail == nullptr)
    {
        return;
    }

    o.setInt(kTrailFlags, trail->kindFlags);
    o.setInt(kTrailWidthShift, trail->widthShift);
    o.setInt(kTrailColour, trail->colour);
    o.setInt(kTrailOffset, trail->offset.x);
    o.setInt(kTrailOffset + 1, trail->offset.y);
    o.setInt(kTrailOffset + 2, trail->offset.z);
    o.setInt(kTrailSteps, trail->steps);
    o.setInt(kTrailAge, trail->age);
    o.setInt(kTrailWidth, trail->width);
    o.setInt(kTrailObject, trail->followed != nullptr ? trail->followed->id : 0);
    o.setInt(kTrailHead, trail->head);

    // The newest place: none written before the first step.
    if (trail->steps != Trail::kFirstSteps)
    {
        const core::fixed::Vector3s& p = trail->points[static_cast<size_t>(trail->head)];

        o.setInt(kTrailPoint, p.x);
        o.setInt(kTrailPoint + 1, p.y);
        o.setInt(kTrailPoint + 2, p.z);
    }
}

// Every object's jamming, an aircraft's stations: its emptied bits, the hash of each station's count and weapon.
void setStoresValues(data::TraceRecordValues& o, const SimObject& object)
{
    o.setInt(kEcm, object.ecm);

    if ((object.flags & kObjectAircraft) == 0)
    {
        o.setInt(kStoresEmptied, 0);
        o.setInt(kStoresHash, 0);

        return;
    }

    const Stations& stations = static_cast<const Aircraft&>(object).stations;
    ContactsHash hash;

    for (const Station& s : stations.station)
    {
        hash.add(s.count);
        hash.add(static_cast<uint8_t>(s.weapon < 0 ? 0 : s.weapon));
    }

    o.setInt(kStoresEmptied, stations.emptied);
    o.setInt(kStoresHash, hash.value());
}

// A weapon's fields: its type, its shooter, the clock it was made at, its collision check, then its class's own; 0 for
// any other object.
void setWeaponValues(data::TraceRecordValues& o, const SimObject& object, const World& world)
{
    for (size_t i = kWeaponType; i < kEffectAge; ++i)
    {
        o.setInt(i, 0);
    }

    const Weapon* weapon = object.weapon();

    if (weapon == nullptr)
    {
        return;
    }

    o.setInt(kWeaponType, weapon->weaponType);
    o.setInt(kWeaponShooter, weapon->shooterId);
    o.setInt(kWeaponCreated, weapon->created);
    o.setInt(kWeaponCollisionCountdown, weapon->collision.countdown);
    o.setInt(kWeaponCollisionFlags, weapon->collision.flags);
    o.setInt(kWeaponCollisionGroundIn, weapon->collision.groundIn);
    o.setInt(kWeaponCollisionTileObjectsIn, weapon->collision.cellObjectsIn);
    o.setInt(kWeaponCollisionObjectsIn, weapon->collision.objectsIn);

    if (const Shell* shell = weapon->shell(); shell != nullptr)
    {
        o.setInt(kWeaponLifetime, shell->lifetime);
        setVector(o, kWeaponFine, shell->velocityFine);
    }

    if (const DropBody* body = weapon->dropBody(); body != nullptr)
    {
        o.setInt(kWeaponAge, body->age);
        o.setInt(kWeaponFine + 1, body->fallFine);
        o.setInt(kDropState, body->state);
        setVector(o, kDropDirection, body->direction);
        o.setInt(kDropFastest, body->fastestFall);
        o.setInt(kDropNoseTurn, body->noseTurn);
        o.setInt(kDropDeceleration, body->deceleration);
        o.setInt(kDropLevelSpeed, body->levelSpeed);
        o.setInt(kDropLevelSteps, body->levelSteps);
        o.setInt(kDropReleaseX, body->releaseX);
        o.setInt(kDropReleaseZ, body->releaseZ);
    }

    if (const GuidedBody* body = weapon->guidedBody(); body != nullptr)
    {
        o.setInt(kWeaponAge, body->age);
        o.setInt(kGuidedState, body->state);
        o.setInt(kGuidedTarget, body->target.id());
        o.setInt(kGuidedOwner, body->owner.id());
        o.setInt(kGuidedDistance, body->targetDistance);
        o.setInt(kGuidedHoldHeight, body->holdHeight);
        o.setInt(kGuidedTerrainIn, body->terrainIn);
        o.setInt(kGuidedMotor, body->motorEntry(world));
    }
}

// An effect's fields: its age, time, scale, drag and fine velocity (0 for one that never moves: the original never
// sets it); 0 for any other object.
void setEffectValues(data::TraceRecordValues& o, const SimObject& object)
{
    for (size_t i = kEffectAge; i < kPlumeObject; ++i)
    {
        o.setInt(i, 0);
    }

    const Effect* effect = object.effect();

    if (effect == nullptr)
    {
        return;
    }

    o.setInt(kEffectAge, effect->age);
    o.setInt(kEffectLifetime, effect->lifetime);
    o.setInt(kEffectScale, effect->scale);
    o.setInt(kEffectDrag, effect->drag);

    if (effect->drag >= 0)
    {
        setVector(o, kEffectFine, effect->velocityFine);
    }
}

// A smoke plume's fields: the object it rises from, its size and age; 0 for any other object.
void setPlumeValues(data::TraceRecordValues& o, const SimObject& object)
{
    const SmokePlume* plume = object.plume();

    o.setInt(kPlumeObject, plume != nullptr && plume->followed != nullptr ? plume->followed->id : 0);
    o.setInt(kPlumeSize, plume != nullptr ? plume->size : 0);
    o.setInt(kPlumeAge, plume != nullptr ? plume->age : 0);
}

// The AI aircraft's fields from kAi on, in kObjectFields' order; every one 0 for any other object.
void setAiValues(data::TraceRecordValues& o, const AiAircraft* a)
{
    if (a == nullptr)
    {
        for (size_t i = kAi; i < kUnitSkill; ++i)
        {
            o.setInt(i, 0);
        }

        return;
    }

    size_t i = kAi;
    const auto put = [&o, &i](int64_t value) { o.setInt(i++, value); };

    put(a->mode);
    put(a->modeStep);
    put(a->phase);
    put(a->manoeuvre);
    put(a->turnStep);
    put(a->nearPoint);
    put(a->waypoint);
    put(a->waypointCount);
    put(a->leader != nullptr ? a->leader->id : 0);
    put(a->joinId);
    put(a->tailId);
    put(a->targetId);
    put(a->flightFlags);
    put(a->aiFlags);
    put(a->taskMask);
    put(a->skillShift);
    put(a->reactionTime);
    put(a->alpha);
    put(a->beta);
    put(a->indicatedSpeed);
    put(a->mach);
    put(a->rates.x);
    put(a->rates.y);
    put(a->rates.z);
    put(a->wantedRates.x);
    put(a->wantedRates.y);
    put(a->wantedRates.z);
    put(a->trimAlpha);
    put(a->wantedSpeed);
    put(a->wantedHeight);
    put(a->minSpeed);
    put(a->maxSpeed);
    put(a->pitchLimit);
    put(a->pitchLimitBase);
    put(a->accel);
    put(a->fuel);
    put(a->slowIn);
    put(a->terrainIn);
    put(a->toPoint.x);
    put(a->toPoint.y);
    put(a->toPoint.z);
    put(a->wantedUp.x);
    put(a->wantedUp.y);
    put(a->wantedUp.z);
    put(a->startHeight);
    put(a->aimPoint.x);
    put(a->aimPoint.y);
    put(a->aimPoint.z);
    put(a->targetDistance);
    put(a->finalDistance);
    put(a->reaimIn);
    put(a->manoeuvreTime);
    put(a->collision.countdown);
    put(a->collision.flags);
    put(a->collision.groundIn);
    put(a->collision.cellObjectsIn);
    put(a->collision.objectsIn);
    put(a->switches.on);

    for (const core::fixed::Vector3i& axis : a->poseFine.axes.axis)
    {
        put(axis.x);
        put(axis.y);
        put(axis.z);
    }

    put(a->poseFine.position.x);
    put(a->poseFine.position.y);
    put(a->poseFine.position.z);
    put(a->searchIn);
    put(a->radarIn);
    put(a->lockTime);
    put(a->missileTime);
    put(a->decoyIn);
    put(a->shots);
    put(a->target.id());
    put(a->target2.id());
    put(a->threat.id());
    put(a->targetRange);
    put(a->rangeRate);
    put(a->targetCos);
    put(a->aspectCos);
}
} // namespace

data::TraceWriteError TraceRecorder::begin(const TraceRunInfo& info)
{
    std::array<data::TraceProperty, 12> properties{{
        {data::kTraceWriter, info.writer},
        {data::kTraceFlight, info.flight},
        {data::kTraceFlightFile, info.flightFile},
        {"flight.sha256", info.sha256},
        {data::kTraceMode, info.mode},
        {data::kTraceSplit, info.split},
        {"seed", info.seed},
        {"writer.code", "this program's simulation"},
    }};
    size_t count = 8;

    // The rates and the corrections only when not the original's (deliberate deviations, sim.md "The rates",
    // corrections.md); the joystick only when it
    // read the controls (sim.md "The joystick").
    if (!info.rates.empty())
    {
        properties[count++] = {"rates", info.rates};
    }

    if (!info.corrections.empty())
    {
        properties[count++] = {"corrections", info.corrections};
    }

    if (!info.joystick.empty())
    {
        properties[count++] = {data::kTraceJoystick, info.joystick};
        properties[count++] = {data::kTraceJoystickCalibration, info.joystickCalibration};
    }

    data::TraceHeadSpec head;

    head.properties = std::span<const data::TraceProperty>(properties).first(count);
    head.controls = info.controls;
    timeField_ = info.timeField;
    head.stepFields =
        std::span<const TraceFieldSpec>(kStepFields).first(timeField_ ? kStepFields.size() : kStepFieldsWithoutTime);
    head.objectFields = kObjectFields;

    return writer_.begin(head);
}

data::TraceWriteError TraceRecorder::record(const World& world, uint32_t step)
{
    setStepValues(writer_.stepValues(), world, timeField_);

    const uint32_t count = static_cast<uint32_t>(world.objects.count());
    data::TraceWriteError error = writer_.beginStep(step, count);

    if (error != data::TraceWriteError::None)
    {
        return error;
    }

    data::TraceRecordValues& o = writer_.objectValues();

    for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        o.setInt(kId, object->id);
        o.setInt(kKind, object->kind);
        o.setInt(kSide, object->side);
        o.setInt(kFlags, object->flags);
        o.setInt(kHealth, object->health);
        setVector(o, kPosition, object->pose.position);

        for (size_t a = 0; a < 3; ++a)
        {
            setVector(o, kAxes + 3 * a, object->pose.axes.axis[a]);
        }

        setVector(o, kVelocity, object->velocity);
        o.setInt(kSpeed, object->speed);
        setVector(o, kAircraftVelocity, object->aircraftVelocity);
        setAiValues(o, (object->flags & kObjectAircraft) != 0 ? world.asAiAircraft(object) : nullptr);
        setUnitValues(o, world, *object);
        setTrailValues(o, *object);
        setStoresValues(o, *object);
        setWeaponValues(o, *object, world);
        setEffectValues(o, *object);
        setPlumeValues(o, *object);
        error = writer_.writeObject();

        if (error != data::TraceWriteError::None)
        {
            return error;
        }
    }

    return writer_.endStep();
}

data::TraceWriteError TraceRecorder::finish(data::TraceEnd end, std::string_view reason)
{
    return writer_.finish(end, reason);
}

} // namespace reborn::sim
