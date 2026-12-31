#include "data/ObjectKinds.h"

#include <bit>

namespace reborn::data
{

std::string_view objectKindsErrorText(ObjectKindsError error)
{
    switch (error)
    {
    case ObjectKindsError::None:
        return "no error";
    case ObjectKindsError::CutShort:
        return "the list ends inside a record or without its end";
    case ObjectKindsError::NameTooLong:
        return "a model's name has no end in its 9 bytes";
    case ObjectKindsError::ShapeDamaged:
        return "a model is damaged";
    }

    return "unknown error";
}

ObjectKindsResult readObjectKinds(std::span<const uint8_t> shapeList, ShapeLookup& lookup, ObjectKindTable& kinds)
{
    kinds = ObjectKindTable{};

    ObjectKindsResult result;
    size_t offset = 0;

    for (size_t kind = 1;; ++kind)
    {
        // The list ends at a record whose first byte is 0, and holds at most the kinds below kObjectKinds.
        if (offset >= shapeList.size())
        {
            result.error = ObjectKindsError::CutShort;
            result.badRecord = kind - 1;

            return result;
        }

        if (shapeList[offset] == 0 || kind >= kObjectKinds)
        {
            return result;
        }

        if (shapeList.size() - offset < sizeof(ShapeListRecord))
        {
            result.error = ObjectKindsError::CutShort;
            result.badRecord = kind - 1;

            return result;
        }

        std::array<uint8_t, sizeof(ShapeListRecord)> plain{};

        for (size_t i = 0; i < plain.size(); ++i)
        {
            plain[i] = shapeList[offset + i];
        }

        const ShapeListRecord record = std::bit_cast<ShapeListRecord>(plain);

        ++result.records;

        size_t length = 0;

        while (length < record.name.size() && record.name[length] != '\0')
        {
            ++length;
        }

        if (length == record.name.size())
        {
            result.error = ObjectKindsError::NameTooLong;
            result.badRecord = kind - 1;

            return result;
        }

        // The name and its extension when it has none.
        std::array<char, 9 + kShapeExtension.size()> fileName{};
        bool hasExtension = false;

        for (size_t i = 0; i < length; ++i)
        {
            fileName[i] = record.name[i];
            hasExtension = hasExtension || record.name[i] == '.';
        }

        size_t size = length;

        if (!hasExtension)
        {
            for (const char c : kShapeExtension)
            {
                fileName[size++] = c;
            }
        }

        uint8_t byte7 = 0;
        const ShapeLookup::Result found = lookup.find(std::string_view(fileName.data(), size), byte7);

        if (found == ShapeLookup::Result::Damaged)
        {
            result.error = ObjectKindsError::ShapeDamaged;
            result.badRecord = kind - 1;

            return result;
        }

        if (found == ShapeLookup::Result::Found)
        {
            ObjectKind& entry = kinds[kind];

            entry.hasShape = true;
            entry.radius = record.radius;
            entry.height = record.height;
            entry.drawDistance = record.drawDistance;
            entry.flags = record.flags;
            entry.health = record.health;
            entry.shapeFlags = byte7;
            entry.wreck = record.wreck;
            entry.halfLength = record.halfLength;
            entry.halfHeight = record.halfHeight;
            entry.halfWidth = record.halfWidth;
            ++result.kept;
        }

        offset += sizeof(ShapeListRecord);
    }
}

} // namespace reborn::data
