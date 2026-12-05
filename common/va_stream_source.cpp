// Human-reviewed

#include "va_stream_source.h"

#include <godot_cpp/core/class_db.hpp>

#include "backend/va_audio_backend.h"
#include "va_engine_util.h"

#include <algorithm>

VAStreamSource::VAStreamSource()
{
}

VAStreamSource::~VAStreamSource()
{
    close_stream();
}

void VAStreamSource::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("open_stream", "format", "frequency"), &VAStreamSource::open_stream);
    ClassDB::bind_method(D_METHOD("push_audio_data", "data"), static_cast<void (VAStreamSource::*)(const PackedByteArray &)>(&VAStreamSource::push_audio_data));
    ClassDB::bind_method(D_METHOD("close_stream"), &VAStreamSource::close_stream);
    ClassDB::bind_method(D_METHOD("is_stream_open"), &VAStreamSource::is_stream_open);
}

bool VAStreamSource::open_stream(int format, int frequency)
{
    close_stream();

    if (!va_pcm_is_valid(format))
    {
        VA_ERROR_NAMED(format, " is not a supported VAPcmFormat");
        return false;
    }

    stream_format = (VAPcmFormat)format;
    stream_frequency = frequency;
    stopped_by_bounds = is_silenced_by_bounds();

    if (!stopped_by_bounds && !start_sound())
        return false;

    stream_open = true;
    stream_ready = false;
    return true;
}

bool VAStreamSource::start_sound()
{
    VAAudioBackend *manager = VAAudioBackend::get_singleton();

    // The singleton is created when the extension loads, before any node can exist, so this would be a plugin bug
    if (!manager)
    {
        VA_ERROR_NAMED("Failed to open the stream, as the vaudio audio backend doesn't exist");
        return false;
    }

    std::unique_ptr<VAStream> new_stream = manager->create_stream(stream_format, stream_frequency);

    if (!new_stream)
    {
        // The backend already logged the reason for failure
        return false;
    }

    VAVoice &voice = *new_stream->get_voice();
    voice.set_gain(get_gain());
    voice.set_pitch(get_pitch());

    // Node-specific customisation (e.g. ambient vs relative has different setup)
    configure_voice(voice);

    // Silence dry output if reverbOnly is enabled
    update_dry_output();

    apply_filters(voice);
    apply_paused(voice);

    stream = new_stream.get();

    VAPlayerVoice entry;
    entry.stream = std::move(new_stream);
    voices.push_back(std::move(entry));
    return true;
}

void VAStreamSource::stop_sound()
{
    for (auto it = voices.begin(); it != voices.end(); ++it)
    {
        if (it->stream.get() == stream)
        {
            voices.erase(it);
            break;
        }
    }

    stream = nullptr;
}

void VAStreamSource::clear_voices()
{
    stream = nullptr;
    VAPlayer::clear_voices();
}

void VAStreamSource::recreate_voices()
{
    // A stream silenced by the bounds is restarted by apply_bounds_rules once it's back inside
    if (stream_open && !stopped_by_bounds && !start_sound())
        VA_WARN_NAMED("The stream failed to create its sound after the audio device was recreated");
}

void VAStreamSource::seek(float time)
{
    VA_WARN_NAMED("A VAStreamSource can't seek, it only plays the audio streamed to it");
}

void VAStreamSource::apply_bounds_rules()
{
    if (!stream_open)
        return;

    // Stop playback when moving out of bounds
    if (is_silenced_by_bounds())
    {
        if (!stream)
            return;

        stop_sound();
        stopped_by_bounds = true;
        return;
    }

    if (!stopped_by_bounds)
        return;

    // Resume playback
    stopped_by_bounds = false;

    if (!start_sound())
    {
        VA_WARN_NAMED("The stream failed to create its sound, so it was closed");
        close_stream();
    }
}

void VAStreamSource::push_audio_data(const PackedByteArray &data)
{
    push_audio_data(data.ptr(), (int)data.size());
}

void VAStreamSource::push_audio_data(const uint8_t *data, int num_bytes)
{
    if (!stream_open)
    {
        VA_ERROR_NAMED("push_audio_data() failed as the stream never opened");
        return;
    }

    // Ignore all data received while outside the world bounds or paused
    if (num_bytes == 0 || stopped_by_bounds || get_stream_paused() || !stream)
        return;

    // Ignore data that arrives before raytracing completed
    if (!stream_ready)
    {
        if (!is_ready_to_play())
            return;

        stream_ready = true;
    }

    stream->enqueue(data, num_bytes);
}

void VAStreamSource::close_stream()
{
    if (!stream_open)
        return;

    stop_sound();
    stream_open = false;
    stopped_by_bounds = false;
}

void VAStreamSource::stop()
{
    close_stream();
    VAPlayer::stop();
}

void VAStreamSource::_validate_property(PropertyInfo &p_property) const
{
    // Hide irrelevant properties
    static const StringName hidden_properties[] = {
        "streams",
        "looping",
        "autoplay",
        "pitch_randomness",
        "volume_randomness_db",
        "playback_no_repeat",
    };

    for (const StringName &hidden_property : hidden_properties)
    {
        if (p_property.name == hidden_property)
        {
            p_property.usage = PROPERTY_USAGE_NONE;
            return;
        }
    }
}

void VAStreamSource::_process(double delta)
{
    VARaytracedSource::_process(delta);

    // stream is a raw pointer into voices. Stream voices never run out of audio, so they only finish when the backend loses them (e.g. the output device was unplugged), and then VAPlayer::_process frees them, so forget the dangling pointer
    if (stream && std::none_of(voices.begin(), voices.end(), [this](const VAPlayerVoice &voice) { return voice.stream.get() == stream; }))
        stream = nullptr;

    process_raytracing(delta);
    apply_bounds_rules();

    // raytrace_once is still allowed, since a stream that doesn't move (e.g. a radio) can keep its first results. Set stream_ready here in case no audio was pushed this frame. A raytrace_once emitter removes itself from the world later this frame, after which is_ready_to_play() is false and push_audio_data() would drop everything
    if (stream_open && !stream_ready && is_ready_to_play())
    {
        stream_ready = true;
    }
}
