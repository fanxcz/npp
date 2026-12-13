# std.audio

Audio wrappers over the optional SDL audio runtime.

| Function | Description |
|---|---|
| audio_load_sound(path) | Loads a sound and returns a runtime handle |
| audio_unload_sound(handle) | Releases a loaded sound |
| audio_play_sound(handle, looped) | Plays or loops a sound |
| audio_stop_sound() | Stops the active sound channel |
| audio_set_volume(value) | Sets sound volume, clamped to 0..1 |
| audio_is_playing() | Reports whether the active sound channel is playing |
| audio_available() | Reports whether the audio runtime initialized |
| audio_error() | Returns the last audio initialization/load error |
| audio_play_tone(frequency, duration_ms, volume) | Plays a generated tone |
| audio_load_music(path) | Loads a music resource |
| audio_play_music(handle, looped) | Starts music; returns whether playback started |
| audio_stop_music() | Stops music |
| audio_set_music_volume(value) | Sets music volume, clamped to 0..1 |

Example:

```npp
import std.audio

fn main() {
    if !audio_available() {
        print(audio_error())
        return
    }

    let click = audio_load_sound("assets/click.wav")
    if click > 0 {
        audio_play_sound(click, false)
        audio_unload_sound(click)
    }
}
```

This module requires the runtime's optional SDL audio dependencies. Availability
and supported codecs depend on the host build. Playback state is exposed for
the active channel, not as an independent state object per sound. The current
API does not expose a mixer graph, per-channel effects, streaming controls or
a separate music-handle unload function.
