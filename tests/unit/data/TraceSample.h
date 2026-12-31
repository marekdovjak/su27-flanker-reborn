// A made-up flight written as a state trace, with the variations the tests need (a field changed, objects in another
// order, shorter, cut short, a newer writer's extra fields and blocks). Used by the unit tests on every platform and by
// tests/tools/TraceSamples.cpp, which writes the traces tools/trace-diff's ctest cases compare. The values mean
// nothing: they only change from step to step and object to object, in every type of the format.
#pragma once

#include "data/Trace.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::test
{

struct SampleFlight
{
    std::string_view writer = "reborn tests";
    std::string_view mode = "FM15";
    uint32_t steps = 10;
    uint32_t objects = 3;
    data::TraceEnd end = data::TraceEnd::Finished;
    std::string_view reason;
    // position.x of the object at `changeObject` in the step `changeStep` changed by `changeBy`.
    int64_t changeStep = -1;
    uint32_t changeObject = 0;
    int32_t changeBy = 0;
    // From this step on, the list's objects 1 and 2 in the other order.
    int64_t swapFrom = -1;
    // From this step on, one more object (id 99) at the list's end.
    int64_t extraFrom = -1;
    // The controls' second entry with another value.
    bool otherControls = false;
    // damage written as an i16, not an i8.
    bool otherDamageType = false;
    // A later writer: a step field `wind` (f32) first, an object field `ammo` (u16) after `side`, an object field of
    // a type this code does not know at the end, a property `note.newer`, a block of an unknown tag before the steps.
    bool newer = false;
};

inline constexpr std::array<data::TraceControl, 3> kSampleControls = {{
    {0, "throttle", 80},
    {16, "stick.x", -200},
    {32, "key.space", 1},
}};

// The values of the object `object` (0, 1, ...; 89 for the extra one, id 99) in the step.
inline void setSampleObject(data::TraceRecordValues& values, const SampleFlight& flight, uint32_t step, uint32_t object)
{
    const int32_t s = static_cast<int32_t>(step);
    const int32_t o = static_cast<int32_t>(object);
    size_t field = 0;

    values.setInt(field++, 10 + o);  // id
    values.setInt(field++, 100 + o); // kind
    values.setInt(field++, o % 2);   // side

    if (flight.newer)
    {
        values.setInt(field++, 150 - s); // ammo
    }

    values.setInt(field++, static_cast<int64_t>(0x80000000u | object)); // flags
    values.setInt(field++, 1000 * o + 10 * s);                          // position.x
    values.setInt(field++, -500 * o - s);                               // position.y
    values.setInt(field++, 3000 + s);                                   // position.z
    values.setInt(field++, s * 4000 + o);                               // pose.yaw (wraps in 16 bits)
    values.setInt(field++, -s);                                         // pose.pitch
    values.setInt(field++, o * 7);                                      // pose.roll
    values.setInt(field++, 250 + o);                                    // speed.x
    values.setInt(field++, -s);                                         // speed.y
    values.setInt(field++, s * s);                                      // speed.z
    values.setInt(field++, -o);                                         // damage
    values.setFloat(field++, 1000.5f - static_cast<float>(s) * 0.25f);  // fuel
    values.setDouble(field++, 18000.125 + o);                           // mass

    if (flight.newer)
    {
        const std::array<uint8_t, 3> blob = {1, 2, static_cast<uint8_t>(step)};

        values.setBytes(field++, blob);
    }
}

inline data::TraceWriteError writeSampleFlight(data::TraceSink& sink, const SampleFlight& flight)
{
    using data::TraceType;
    const std::array<data::TraceProperty, 7> properties = {{
        {"writer", flight.writer},
        {"flight", "mission"},
        {"flight.file", "TEST.MIS"},
        {"mode", flight.mode},
        {"split", "forced 0"},
        {"seed", "12345"},
        {"note.newer", "a later writer"},
    }};
    std::array<data::TraceControl, 3> controls = kSampleControls;

    if (flight.otherControls)
    {
        controls[1].value = -201;
    }

    constexpr std::array<data::TraceFieldSpec, 4> kStepFields = {{
        {"split", TraceType::U8, 0},
        {"random.sim", TraceType::U32, 0},
        {"clock", TraceType::I64, 0},
        {"ticks", TraceType::U64, 0},
    }};
    constexpr std::array<data::TraceFieldSpec, 5> kNewerStepFields = {{
        {"wind", TraceType::F32, 0},
        {"split", TraceType::U8, 0},
        {"random.sim", TraceType::U32, 0},
        {"clock", TraceType::I64, 0},
        {"ticks", TraceType::U64, 0},
    }};
    std::array<data::TraceFieldSpec, 16> objectFields = {{
        {"id", TraceType::U32, 0},
        {"kind", TraceType::U16, 0},
        {"side", TraceType::U8, 0},
        {"flags", TraceType::U32, 0},
        {"position.x", TraceType::I32, 0},
        {"position.y", TraceType::I32, 0},
        {"position.z", TraceType::I32, 0},
        {"pose.yaw", TraceType::I16, 0},
        {"pose.pitch", TraceType::I16, 0},
        {"pose.roll", TraceType::I16, 0},
        {"speed.x", TraceType::I32, 0},
        {"speed.y", TraceType::I32, 0},
        {"speed.z", TraceType::I32, 0},
        {"damage", TraceType::I8, 0},
        {"fuel", TraceType::F32, 0},
        {"mass", TraceType::F64, 0},
    }};

    if (flight.otherDamageType)
    {
        objectFields[13].type = TraceType::I16;
    }

    std::array<data::TraceFieldSpec, 18> newerObjectFields{};
    size_t newerCount = 0;

    for (size_t i = 0; i < objectFields.size(); ++i)
    {
        newerObjectFields[newerCount++] = objectFields[i];

        if (objectFields[i].name == "side")
        {
            newerObjectFields[newerCount++] = {"ammo", TraceType::U16, 0};
        }
    }

    newerObjectFields[newerCount++] = {"extra.blob", static_cast<TraceType>(200), 3};

    data::TraceHeadSpec head;

    head.properties = std::span<const data::TraceProperty>(properties.data(), flight.newer ? 7 : 6);
    head.controls = controls;
    head.stepFields = flight.newer ? std::span<const data::TraceFieldSpec>(kNewerStepFields)
                                   : std::span<const data::TraceFieldSpec>(kStepFields);
    head.objectFields = flight.newer ? std::span<const data::TraceFieldSpec>(newerObjectFields.data(), newerCount)
                                     : std::span<const data::TraceFieldSpec>(objectFields);

    data::TraceWriter writer(sink);
    data::TraceWriteError error = writer.begin(head);

    if (error != data::TraceWriteError::None)
    {
        return error;
    }

    if (flight.newer)
    {
        // A block of a tag a later version might add: "XTRA", 3 bytes.
        const std::array<uint8_t, 11> block = {'X', 'T', 'R', 'A', 3, 0, 0, 0, 7, 8, 9};

        if (!sink.write(block))
        {
            return data::TraceWriteError::SinkFailed;
        }
    }

    for (uint32_t step = 0; step < flight.steps && error == data::TraceWriteError::None; ++step)
    {
        data::TraceRecordValues& values = writer.stepValues();
        size_t field = 0;

        if (flight.newer)
        {
            values.setFloat(field++, 3.5f + static_cast<float>(step));
        }

        values.setInt(field++, 0);
        values.setInt(field++, static_cast<int64_t>(12345u * (step + 1)));
        values.setInt(field++, static_cast<int64_t>(step) * 625 - 1);
        values.setInt(field++, static_cast<int64_t>(0xF000000000000000ull + step));

        const bool extra = flight.extraFrom >= 0 && step >= flight.extraFrom;
        const uint32_t count = flight.objects + (extra ? 1 : 0);

        error = writer.beginStep(step, count);

        for (uint32_t place = 0; place < count && error == data::TraceWriteError::None; ++place)
        {
            uint32_t object = place;

            if (flight.swapFrom >= 0 && step >= flight.swapFrom && (place == 1 || place == 2))
            {
                object = 3 - place;
            }

            if (place == flight.objects)
            {
                object = 89; // id 99
            }

            setSampleObject(writer.objectValues(), flight, step, object);

            if (static_cast<int64_t>(step) == flight.changeStep && place == flight.changeObject)
            {
                const size_t positionX = flight.newer ? 5 : 4;

                writer.objectValues().setInt(positionX,
                                             1000 * static_cast<int64_t>(object) + 10 * step + flight.changeBy);
            }

            error = writer.writeObject();
        }

        if (error == data::TraceWriteError::None)
        {
            error = writer.endStep();
        }
    }

    if (error == data::TraceWriteError::None && flight.end != data::TraceEnd::Unfinished)
    {
        error = writer.finish(flight.end, flight.reason);
    }

    return error;
}

} // namespace reborn::test
