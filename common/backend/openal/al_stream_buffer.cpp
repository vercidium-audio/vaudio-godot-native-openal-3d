// Human-created

#include "al_stream_buffer.h"

#include "va_engine_util.h"
#include "openal_backend.h"

ALStreamBuffer::~ALStreamBuffer()
{
    destroy();
}

void ALStreamBuffer::destroy()
{
    OpenALBackend *manager = OpenALBackend::get_singleton();

    if (handle != 0 && manager)
        manager->delete_buffer(handle);

    handle = 0;
    queue.clear();
}

bool ALStreamBuffer::create(VAPcmFormat format, int frequency)
{
    OpenALBackend *manager = OpenALBackend::get_initialized_singleton("create an ALStreamBuffer");

    if (!manager)
        return false;

    // This function may be missing if another OpenAL library was swapped in
    if (!manager->al_buffer_callback_soft())
    {
        static bool logged = false;

        if (!logged)
        {
            logged = true;
            VA_BACKEND_ERROR("Can't create an ALStreamBuffer because the OpenAL library doesn't support AL_SOFT_callback_buffer. Use the OpenAL Soft library from the plugin's bin folder");
        }

        return false;
    }

    // Reject invalid frequencies
    if (frequency <= 0)
    {
        VA_ERROR("Can't create an ALStreamBuffer because its frequency is ", frequency, " Hz. It must match the sample rate of the pushed audio, e.g. 44100");
        return false;
    }

    destroy();
    queue.reset(format);

    ALuint new_handle = manager->gen_buffer();

    if (new_handle == 0)
    {
        // TODO - why could gen_buffer() fail?
        VA_ERROR("Can't create an ALStreamBuffer because a buffer could not be created. Potentially too many sounds are playing at once");
        return false;
    }

    // Clear errors
    manager->al_get_error()(); // TODO - ()() pattern is ugly
    manager->al_buffer_callback_soft()(new_handle, OpenALBackend::to_al(format), frequency, &ALStreamBuffer::buffer_callback, this);

    ALenum error = manager->al_get_error()();

    if (error != AL_NO_ERROR)
    {
        VA_BACKEND_ERROR("Failed to create an ALStreamBuffer. AL error code: ", ALErrorToString(error));
        manager->delete_buffer(new_handle);
        return false;
    }

    handle = new_handle;
    return true;
}

ALsizei AL_APIENTRY ALStreamBuffer::buffer_callback(ALvoid *userptr, ALvoid *sampledata, ALsizei numbytes) noexcept
{
    static_cast<ALStreamBuffer *>(userptr)->queue.read(static_cast<uint8_t *>(sampledata), numbytes);
    return numbytes;
}
