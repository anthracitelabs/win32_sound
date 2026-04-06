#if !defined(SOUND_H)


#define ArrayCount(Array) (sizeof(Array) / sizeof((Array)[0]))

#define Assert(Expression) if (!(Expression)) { *(int *)0 = 0; }

inline u32 SafeTruncateUInt64(u64 Value)
{
    Assert(Value <= 0xFFFFFFFF);
    u32 Result = (u32)Value;
    return (Result);
}

struct game_sound_output_buffer
{
  int SamplesPerSecond;
  int SampleCount;
  s16* Samples;
};

#define SOUND_H
#endif
