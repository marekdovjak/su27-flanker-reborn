#include "app/ReliefShots.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace reborn::app
{

namespace
{

std::string environment(const char* name)
{
    char* value = nullptr;
    size_t size = 0;
    std::string text;
    if (_dupenv_s(&value, &size, name) == 0 && value != nullptr)
    {
        text = value;
    }
    std::free(value);
    return text;
}

FILE* opened(const std::string& path, const char* how)
{
    FILE* file = nullptr;
    return !path.empty() && fopen_s(&file, path.c_str(), how) == 0 ? file : nullptr;
}

} // namespace

std::vector<ReliefShot> reliefShots()
{
    std::vector<ReliefShot> shots;
    FILE* file = opened(environment("REBORN_RELIEF_SHOTS"), "r");
    if (file == nullptr)
    {
        return shots;
    }
    char name[64];
    ReliefShot s;
    while (fscanf_s(file, "%63s %lf %lf %lf %lf %lf", name, static_cast<unsigned>(sizeof name), &s.x, &s.z, &s.height,
                    &s.heading, &s.pitch) == 6)
    {
        s.name = name;
        shots.push_back(s);
    }
    fclose(file);
    return shots;
}

int reliefLevel()
{
    return std::atoi(environment("REBORN_RELIEF").c_str());
}

void aimReliefShot(const ReliefShot& shot, sim::MapFiles& files, scene::FrameSnapshot& snapshot)
{
    auto ground = std::make_unique<sim::Ground>(files);
    const int32_t x = static_cast<int32_t>(shot.x * 32.0);
    const int32_t z = static_cast<int32_t>(shot.z * 32.0);
    core::fixed::Pose& pose = snapshot.camera.pose;
    pose.position = {x, ground->height(z, x).height + static_cast<int32_t>(shot.height * 32.0), z};
    const double h = shot.heading * 3.14159265358979 / 180.0;
    const double p = shot.pitch * 3.14159265358979 / 180.0;
    const auto row = [](double a, double b, double c)
    {
        return core::fixed::Vector3s{static_cast<int16_t>(std::lround(a * 16383.0)),
                                     static_cast<int16_t>(std::lround(b * 16383.0)),
                                     static_cast<int16_t>(std::lround(c * 16383.0))};
    };
    pose.axes.axis[0] = row(std::cos(h), 0.0, -std::sin(h));
    pose.axes.axis[1] = row(std::sin(h) * std::sin(p), -std::cos(p), std::cos(h) * std::sin(p));
    pose.axes.axis[2] = row(std::sin(h) * std::cos(p), std::sin(p), std::cos(h) * std::cos(p));
    snapshot.camera.subject = scene::CameraSubject{};
    snapshot.camera.outside = scene::OutsidePlacement{};
    snapshot.view = scene::ViewKind::Outside;
    snapshot.viewDrawn = true;
    snapshot.eyeHeight = pose.position.y;
}

void writeReliefHeights(sim::MapFiles& files)
{
    FILE* file = opened(environment("REBORN_RELIEF_HEIGHTS"), "wb");
    double x0 = 0.0;
    double z0 = 0.0;
    double step = 0.0;
    int columns = 0;
    int rows = 0;
    if (file == nullptr ||
        sscanf_s(environment("REBORN_RELIEF_AREA").c_str(), "%lf %lf %lf %d %d", &x0, &z0, &step, &columns, &rows) != 5)
    {
        return;
    }
    auto ground = std::make_unique<sim::Ground>(files);
    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < columns; ++c)
        {
            const int32_t x = static_cast<int32_t>((x0 + c * step) * 32.0);
            const int32_t z = static_cast<int32_t>((z0 + r * step) * 32.0);
            const int16_t metres = static_cast<int16_t>(ground->height(z, x).height / 32);
            fwrite(&metres, sizeof metres, 1, file);
        }
    }
    fclose(file);
}

} // namespace reborn::app
