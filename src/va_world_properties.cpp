// AI-created

#include "backend/va_audio_backend.h"
#include "va_conversions.h"
#include "va_emitter.h"
#include "va_engine_util.h"
#include "va_world.h"

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>

namespace va_godot
{

void VAWorld::set_position(const Vector3 &value)
{
    Node3D::set_position(value);
    update_gizmos();

    if (!world || bounds_follow == BOUNDS_FOLLOW_LISTENER)
        return;

    place_bounds();
}

void VAWorld::set_bounds_size(Vector3 value)
{
    bounds_size = clamp_bounds_size(value);
    update_gizmos();

    if (!world)
        return;

    VAResult result = vaWorldSetSize(world, ToVAudio(bounds_size));

    if (result != VA_SUCCESS)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world size (may be negative or NaN/Infinity)");

    // Stay centred on the listener, where a fixed box keeps its minimum corner
    if (bounds_follow == BOUNDS_FOLLOW_LISTENER)
        place_bounds();
}

Vector3 VAWorld::get_bounds_position() const
{
    return world ? FromVAudio(vaWorldGetPosition(world)) : get_position();
}

bool VAWorld::is_within_bounds(const Vector3 &position) const
{
    Vector3 min = get_bounds_position();
    Vector3 max = min + bounds_size;
    return position.x >= min.x && position.y >= min.y && position.z >= min.z && position.x <= max.x && position.y <= max.y && position.z <= max.z;
}

void VAWorld::set_bounds_follow(int value)
{
    bounds_follow = value;
    reclamp_bounds_size();

    if (world)
        place_bounds();
}

void VAWorld::set_bounds_update_distance(float value)
{
    bounds_update_distance = MAX(0.0f, value);
    reclamp_bounds_size();
}

Vector3 VAWorld::get_bounds_target() const
{
    if (bounds_follow != BOUNDS_FOLLOW_LISTENER)
        return get_position();

    return listener ? listener->get_global_position() - bounds_size * 0.5f : bounds_position;
}

void VAWorld::place_bounds()
{
    bounds_position = get_bounds_target();
    bounds_listener = listener;

    VAResult result = vaWorldSetPosition(world, ToVAudio(bounds_position));

    if (result != VA_SUCCESS)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world position (may be NaN/Infinity)");
}

void VAWorld::follow_bounds()
{
    if (bounds_follow != BOUNDS_FOLLOW_LISTENER)
        return;

    if (!listener)
    {
        bounds_listener = nullptr;
        return;
    }

    // A new current listener gets centred bounds whatever bounds_update_distance is
    if (listener != bounds_listener)
    {
        place_bounds();
        return;
    }

    Vector3 target = get_bounds_target();

    // Every move of the bounds re-checks all raytraced trails, so they move in steps
    if (target != bounds_position && target.distance_squared_to(bounds_position) >= bounds_update_distance * bounds_update_distance)
        place_bounds();
}

Vector3 VAWorld::clamp_bounds_size(Vector3 size) const
{
    // Properties load in any order, so _ready clamps the final values
    if (!is_inside_tree() || bounds_follow != BOUNDS_FOLLOW_LISTENER)
        return size;

    float minimum = bounds_update_distance * 2.0f;
    return Vector3(MAX(size.x, minimum), MAX(size.y, minimum), MAX(size.z, minimum));
}

void VAWorld::reclamp_bounds_size()
{
    if (clamp_bounds_size(bounds_size) != bounds_size)
        set_bounds_size(bounds_size);
}

void VAWorld::set_bounds_color(Color value)
{
    bounds_color = value;
    update_gizmos();
}

void VAWorld::set_world_name(const String &value)
{
    world_name = value;
    apply_world_name();
}

void VAWorld::apply_world_name()
{
    if (!world)
        return;

    String name = world_name.is_empty() ? String(get_name()) : world_name;
    vaWorldSetName(world, name.utf8().get_data());
}

void VAWorld::set_epsilon(float value)
{
    epsilon = value;

    if (!world)
        return;

    VAResult result = vaWorldSetEpsilon(world, value);

    if (result != VA_SUCCESS)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world epsilon (may be NaN/Infinity)");
}

void VAWorld::set_render_layers(uint32_t value)
{
    if (render_layers == value)
        return;

    render_layers = value;
    rebuild_primitives();
}

void VAWorld::set_collision_layers(uint32_t value)
{
    if (collision_layers == value)
        return;

    collision_layers = value;
    rebuild_primitives();
}

void VAWorld::set_maximum_grouped_reverb_count(int value)
{
    maximum_grouped_reverb_count = std::max(0, value);

    if (!world)
        return;

    VAResult result = vaWorldSetMaximumGroupedReverbCount(world, maximum_grouped_reverb_count);

    if (result != VA_SUCCESS)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world maximum grouped reverb count (may be < 1)");
}

void VAWorld::set_meters_per_unit(float value)
{
    meters_per_unit = std::max(0.0001f, value);

    if (world)
    {
        VAResult result = vaWorldSetMetersPerUnit(world, meters_per_unit);

        if (result != VA_SUCCESS && result != VA_UNCHANGED)
            VA_ERROR_NAMED_RESULT(result, "Failed to set world meters per unit (may be <= 0, NaN or Infinity)");
    }

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_meters_per_unit(meters_per_unit);
}

void VAWorld::set_speed_of_sound(float value)
{
    speed_of_sound = std::max(0.0001f, value);

    if (world)
    {
        VAResult result = vaWorldSetInverseSpeedOfSound(world, 1.0f / speed_of_sound);

        if (result != VA_SUCCESS && result != VA_UNCHANGED)
            VA_ERROR_NAMED_RESULT(result, "Failed to set world speed of sound (may be <= 0, NaN or Infinity)");
    }

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_speed_of_sound(speed_of_sound);
}

void VAWorld::set_master_volume(float value)
{
    master_volume = value;

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_master_volume(master_volume);
}

void VAWorld::set_distance_model(int value)
{
    distance_model = value;

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_distance_model(distance_model);
}

void VAWorld::set_doppler_scale(float value)
{
    doppler_scale = std::max(0.0f, value);

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_doppler_scale(doppler_scale);
}

void VAWorld::set_reverb_only(bool value)
{
    reverb_only = value;

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_reverb_only(reverb_only);
}

void VAWorld::set_humidity(float value)
{
    humidity = value;

    if (!world)
        return;

    VAResult result = vaWorldSetAirAbsorptionHumidity(world, value);

    if (result != VA_SUCCESS && result != VA_UNCHANGED)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world humidity (may be < 0, > 1, NaN or Infinity)");
}

void VAWorld::set_temperature(float value)
{
    temperature = value;

    if (!world)
        return;

    VAResult result = vaWorldSetAirAbsorptionTemperature(world, value);

    if (result != VA_SUCCESS && result != VA_UNCHANGED)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world temperature (may be <= -273.15, NaN or Infinity)");
}

void VAWorld::set_pressure(float value)
{
    pressure = value;

    if (!world)
        return;

    VAResult result = vaWorldSetAirAbsorptionPressure(world, value);

    if (result != VA_SUCCESS && result != VA_UNCHANGED)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world pressure (may be <= 0, NaN or Infinity)");
}

void VAWorld::set_reference_frequency_lf(float value)
{
    reference_frequency_lf = std::max(0.0001f, value);

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_reference_frequency_lf(reference_frequency_lf);

    if (!world)
        return;

    VAResult result = vaWorldSetReferenceFrequencyLF(world, reference_frequency_lf);

    if (result != VA_SUCCESS && result != VA_UNCHANGED)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world LF reference frequency (may be <= 0, NaN or Infinity)");
}

void VAWorld::set_reference_frequency_hf(float value)
{
    reference_frequency_hf = std::max(0.0001f, value);

    if (VAAudioBackend::get_singleton())
        VAAudioBackend::get_singleton()->set_reference_frequency_hf(reference_frequency_hf);

    if (!world)
        return;

    VAResult result = vaWorldSetReferenceFrequencyHF(world, reference_frequency_hf);

    if (result != VA_SUCCESS && result != VA_UNCHANGED)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world HF reference frequency (may be <= 0, NaN or Infinity)");
}

void VAWorld::set_emitters_outside_the_world_are_muffled(bool value)
{
    emitters_outside_the_world_are_muffled = value;

    if (!world)
        return;

    // No need to check result
    vaWorldSetEmittersOutsideTheWorldAreMuffled(world, value);
}

void VAWorld::set_occlusion_rays_lose_energy_from_world_bounds(bool value)
{
    occlusion_rays_lose_energy_from_world_bounds = value;

    if (!world)
        return;

    // No need to check result
    vaWorldSetOcclusionRaysLoseEnergyFromWorldBounds(world, value);
}

void VAWorld::set_maximum_concurrency_level(int value)
{
    maximum_concurrency_level = std::max(0, value);

    if (!world)
        return;

    // 0 maps to processor count - 1
    if (value == 0)
        value = std::max(1, OS::get_singleton()->get_processor_count() - 1);

    VAResult result = vaWorldSetMaximumConcurrencyLevel(world, value);

    if (result != VA_SUCCESS)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world maximum concurrency level (may be < 1)");
}

void VAWorld::set_work_item_count(int value)
{
    // Editor field has a range hint of 1+, but callers can still pass 0 or below via code.
    work_item_count = std::max(0, value);

    if (!world)
        return;

    VAResult result = vaWorldSetWorkItemCount(world, work_item_count);

    if (result != VA_SUCCESS)
        VA_ERROR_NAMED_RESULT(result, "Failed to set world work item count (may be < 1)");
}

double VAWorld::get_main_thread_time() const
{
    return vaWorldGetMainThreadTime(world);
}

double VAWorld::get_preparation_time() const
{
    return vaWorldGetPreparationTime(world);
}

double VAWorld::get_raytracing_time() const
{
    return vaWorldGetRaytracingTime(world);
}

double VAWorld::get_analysis_time() const
{
    return vaWorldGetAnalysisTime(world);
}

int VAWorld::get_grouped_reverb_count() const
{
    return vaWorldGetGroupedReverbCount(world);
}

float VAWorld::get_grouped_reverb_gain_lf(int index) const
{
    return vaWorldGetGroupedReverb(world)[index]->gainLF;
}

float VAWorld::get_grouped_reverb_gain_hf(int index) const
{
    return vaWorldGetGroupedReverb(world)[index]->gainHF;
}

float VAWorld::get_grouped_reverb_decay_time(int index) const
{
    return vaWorldGetGroupedReverb(world)[index]->decayTime;
}

bool VAWorld::export_to_file(const String &file_path)
{
    VAResult result = vaWorldExport(world, file_path.utf8().get_data());

    if (result != VA_SUCCESS)
    {
        VA_ERROR_NAMED_RESULT(result, "Failed to export the world to '", file_path, "'");
        return false;
    }

    return true;
}

} // namespace va_godot
