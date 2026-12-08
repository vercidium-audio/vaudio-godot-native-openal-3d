// AI-created

#pragma once

#include <godot_cpp/variant/vector3.hpp>

#include "al_functions.h"

using namespace godot;

class OpenALBackend;

// The length of an AL buffer in seconds, or 0 if there isn't one
float al_buffer_length(ALuint buffer);

// Owns one OpenAL source (a single play instance).
class ALSourceHandle
{
private:
    ALuint handle = 0;
    ALuint buffer = 0;
    bool looping = false;

    // The backend, or nullptr if there's no source or OpenAL isn't running
    OpenALBackend *backend() const;

    void set_int(ALenum param, ALint value);
    void set_float(ALenum param, ALfloat value);
    void set_vector(ALenum param, const Vector3 &value);

public:
    ALSourceHandle() = default;
    ~ALSourceHandle();

    ALSourceHandle(const ALSourceHandle &) = delete;
    ALSourceHandle &operator=(const ALSourceHandle &) = delete;

    // Allocates a new OpenAL source via alGenSources. Returns false (with a Godot error already logged) on failure - handle() stays 0 in that case.
    bool create();

    void destroy();

    void set_buffer(ALuint buffer_handle);
    void play();
    void stop();
    void pause();

    // AL_SOURCE_STATE, or 0 if the source is no longer valid
    ALint get_state() const;

    // Moves to this many seconds in, or the start time once played if it hasn't started yet
    void set_seconds_offset(float seconds);
    float get_seconds_offset() const;

    // The length of the attached buffer in seconds, or 0 if there isn't one
    float get_buffer_length() const;

    bool get_looping() const
    {
        return looping;
    }

    // True once AL_SOURCE_STATE reports AL_STOPPED, or the source is no longer valid. Looping sources only finish once stopped.
    bool is_finished() const;

    void set_gain(float gain);
    void set_pitch(float pitch);
    void set_looping(bool value);
    void set_relative(bool value);
    void set_max_distance(float value);
    void set_reference_distance(float value);
    void set_rolloff_factor(float value);
    void set_position(const Vector3 &position);
    void set_velocity(const Vector3 &velocity);

    // Whether a stereo buffer is panned in 3D (OpenAL Soft leaves stereo unspatialised by default)
    void set_spatialized(bool value);

    // Attaches (or clears, if filter_handle is 0/AL_FILTER_NULL) an EFX lowpass filter to this source's dry/direct path.
    void set_direct_filter(ALuint filter_handle);

    // Routes this source's wet/reverb send (aux send index 0) to the given effect slot, optionally through a lowpass
    // filter (0/AL_FILTER_NULL for no filtering, matching fullReverb=true's convention of sending the clean signal).
    void set_reverb_send(ALuint effect_slot_handle, ALuint reverb_filter_handle = 0);

    ALuint get_handle() const
    {
        return handle;
    }

    ALuint get_buffer() const
    {
        return buffer;
    }

    bool is_valid() const
    {
        return handle != 0;
    }
};
