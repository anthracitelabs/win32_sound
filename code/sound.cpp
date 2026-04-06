// sound.cpp "include" file


#include "sound.h"
#include "samples.h"

internal void GameOutputSound(game_sound_output_buffer *SoundBuffer, int ToneHz)
{
    s16 *SampleOut = SoundBuffer->Samples;

    static size_t WavIndex = 0;

    for (int SampleIndex = 0; SampleIndex < SoundBuffer->SampleCount; ++SampleIndex)
    {
        if(WavIndex == 1870)
            WavIndex = 0;

        s16 SampleValue = (s16)(left[WavIndex]);

        *SampleOut++ = SampleValue;
        *SampleOut++ = SampleValue;

        WavIndex++;
    }
}

internal void GameOutputSound___(game_sound_output_buffer *SoundBuffer, int ToneHz)
{
    local_persist f32 tSine;
    s16 ToneVolume = 3000;
    int WavePeriod = SoundBuffer->SamplesPerSecond / ToneHz;

    s16 *SampleOut = SoundBuffer->Samples;

    for (int SampleIndex = 0; SampleIndex < SoundBuffer->SampleCount; ++SampleIndex)
    {
      f32 SineValue = sinf(tSine);
      s16 SampleValue = (s16)(SineValue * ToneVolume);

      *SampleOut++ = SampleValue;
      *SampleOut++ = SampleValue;
      
      tSine += 2.0f * Pi32 * 1.0f / (f32)WavePeriod;
    }
}

