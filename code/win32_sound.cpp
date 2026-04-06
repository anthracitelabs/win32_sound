#include <math.h>
#include <stdint.h>

#define internal static               // If a static keyword is applied to a function, the function is marked as “internal” to that specific file, and no one from outside may access it.
#define local_persist static          // Locally persistent static variable stays around similar to a global_variable but it's locally scoped.
#define global_variable static        // global_variable is a variable that, once declared, is available in the entirety of the file it's in.
#define Pi32 3.14159265359f

// unsigned integers
typedef uint8_t u8;     // 1-byte long unsigned integer
typedef uint16_t u16;   // 2-byte long unsigned integer
typedef uint32_t u32;   // 4-byte long unsigned integer
typedef uint64_t u64;   // 8-byte long unsigned integer
// signed integers
typedef int8_t s8;      // 1-byte long signed integer
typedef int16_t s16;    // 2-byte long signed integer
typedef int32_t s32;    // 4-byte long signed integer
typedef int64_t s64;    // 8-byte long signed integer
typedef float f32;
typedef double f64;

#include "sound.h"
#include "sound.cpp"

#include <windows.h>
#include <stdio.h>

#include <dsound.h>


struct win32_sound_output
{
    int SamplesPerSecond;
    u32 RunningSampleIndex;
    int BytesPerSample;
    int SecondaryBufferSize;
    f32 tSine;
    int LatencySampleCount;
};


global_variable bool GlobalRunning;
global_variable IDirectSoundBuffer *GlobalSecondaryBuffer;
global_variable s64 GlobalPerfCountFrequency;


#define DIRECT_SOUND_CREATE(name) HRESULT WINAPI name(LPCGUID pcGuidDevice, LPDIRECTSOUND *ppDS, LPUNKNOWN pUnkOuter)
typedef DIRECT_SOUND_CREATE(direct_sound_create);


internal void Win32InitDSound(HWND Window, s32 SamplesPerSecond, s32 BufferSize)
{
   HMODULE DSoundLibrary = LoadLibraryA("dsound.dll");
   if(DSoundLibrary)
   {
      // NOTE(casey): Get a DirectSound object 
      direct_sound_create *DirectSoundCreate = (direct_sound_create*) GetProcAddress(DSoundLibrary, "DirectSoundCreate");
      IDirectSound *DirectSound;
      if(DirectSoundCreate && SUCCEEDED(DirectSoundCreate(0, &DirectSound, 0)))
      {
          /* Unfortunately, this structure has the members which depend upon each other, so it's imperative that we set them in a different order from how they appear here. */
          WAVEFORMATEX WaveFormat = {};
          WaveFormat.wFormatTag = WAVE_FORMAT_PCM; /* wFormatTag: The format of the waveform-audio. We're going to be working with the PCM method (i.e. Pulse-Code Modulation), so the format tag would be WAVE_FORMAT_PCM. */
          WaveFormat.nChannels = 2; /* We want stereo sound, so we pass 2. */
          WaveFormat.nSamplesPerSec = SamplesPerSecond; /* We're going to have it passed as a parameter to our function */
          WaveFormat.wBitsPerSample = 16; /* We want 16 bits per sample (CD quality), so that's what we're going to pass. */
          WaveFormat.nBlockAlign = (WaveFormat.nChannels * WaveFormat.wBitsPerSample) / 8; /* How many bytes are there per unit of samples.
                                        * Since we pass two channels in Left-Right sequence, we can simply compute nChannels times wBitsPerSample, divided by the number of bits in a byte (8). */
          WaveFormat.nAvgBytesPerSec = WaveFormat.nSamplesPerSec * WaveFormat.nBlockAlign; /* How many bytes will the samples occupy in one second. We can calculate it by multiplying nSamplesPerSecond for nBlockAlign. */
          WaveFormat.cbSize = 0; /* Size of any extra information we might want to pass. We don't have any, so just leave it at 0. */ 
          
          // NOTE(casey): Set cooperative level
          if (SUCCEEDED(DirectSound->SetCooperativeLevel(Window, DSSCL_PRIORITY)))
          {
              // NOTE(casey): "Create" a primary buffer
              DSBUFFERDESC BufferDescription = {};
              BufferDescription.dwSize = sizeof(BufferDescription);
              BufferDescription.dwFlags = DSBCAPS_PRIMARYBUFFER;
              IDirectSoundBuffer *PrimaryBuffer; 
              if(SUCCEEDED(DirectSound->CreateSoundBuffer(&BufferDescription, &PrimaryBuffer, 0)))
              {
                  // Set up primary buffer
                  HRESULT Result = PrimaryBuffer->SetFormat(&WaveFormat);
                  if (SUCCEEDED(Result))
                  {
                      // NOTE(casey): We have finally set the format of the primary buffer!
                      OutputDebugStringA("[OK] We have finally set the format of the primary buffer!\n");
                  }
                  else
                  {
                      OutputDebugStringA("[ERROR] There was a problem setting the format of the primary buffer!\n");
                  }

              }
          }

          // NOTE(casey): "Create" a secondary buffer         
          DSBUFFERDESC BufferDescription = {};
          BufferDescription.dwSize = sizeof(BufferDescription);
          BufferDescription.dwBufferBytes = BufferSize;
          BufferDescription.lpwfxFormat = &WaveFormat;
          
          if(SUCCEEDED(DirectSound->CreateSoundBuffer(&BufferDescription, &GlobalSecondaryBuffer, 0)))
          {
              OutputDebugStringA("[OK] Secondary buffer created successfully!\n");
          }
      }
      OutputDebugStringA("[OK] sound library was loaded successfully!\n");
   }
   else
   {
      OutputDebugStringA("[ERROR] sound library could not be loaded!\n");
   }
}

internal void Win32ClearBuffer(win32_sound_output *SoundOutput)
{
    VOID *Region1;
    DWORD Region1Size;
    VOID *Region2;
    DWORD Region2Size;
    if(SUCCEEDED(GlobalSecondaryBuffer->Lock(0, SoundOutput->SecondaryBufferSize, 
                    &Region1, &Region1Size,
                    &Region2, &Region2Size,
                    0)))
    {
        u8 *DestSample = (u8 *)Region1;
        for(DWORD ByteIndex = 0; ByteIndex < Region1Size; ++ByteIndex)
        {
            *DestSample++ = 0;
        }
        
        DestSample = (u8 *)Region2;
        for(DWORD ByteIndex = 0; ByteIndex < Region2Size; ++ByteIndex)
        {
            *DestSample++ = 0;
        }

        GlobalSecondaryBuffer->Unlock(Region1, Region1Size, Region2, Region2Size);
    }
}

internal void Win32FillSoundBuffer(win32_sound_output *SoundOutput, DWORD ByteToLock, DWORD BytesToWrite, 
        game_sound_output_buffer *SourceBuffer)
{
    VOID *Region1;
    DWORD Region1Size;
    VOID *Region2;
    DWORD Region2Size;
    if (SUCCEEDED(GlobalSecondaryBuffer->Lock(ByteToLock, BytesToWrite,
                    &Region1, &Region1Size,
                    &Region2, &Region2Size, 
                    0)))
    {
        DWORD Region1SampleCount = Region1Size / SoundOutput->BytesPerSample;
        s16 *DestSample = (s16 *)Region1;
        s16 *SourceSample = SourceBuffer->Samples;

        for (DWORD SampleIndex = 0; SampleIndex < Region1SampleCount; ++SampleIndex)
        {
            *DestSample++ = *SourceSample++;
            *DestSample++ = *SourceSample++;
            ++SoundOutput->RunningSampleIndex;
        }

        DWORD Region2SampleCount = Region2Size / SoundOutput->BytesPerSample;
        DestSample = (s16 *)Region2;
        for (DWORD SampleIndex = 0; SampleIndex < Region2SampleCount; ++SampleIndex)
        {
            *DestSample++ = *SourceSample++;
            *DestSample++ = *SourceSample++;
            ++SoundOutput->RunningSampleIndex;
        }

        GlobalSecondaryBuffer->Unlock(Region1, Region1Size, Region2, Region2Size);
    }
}

inline LARGE_INTEGER Win32GetWallClock()
{
    LARGE_INTEGER Result;
    QueryPerformanceCounter(&Result);
    return (Result);
}

inline f32 Win32GetSecondsElapsed(LARGE_INTEGER Start, LARGE_INTEGER End)
{
    f32 Result = (f32)(End.QuadPart - Start.QuadPart) / (f32)GlobalPerfCountFrequency;
    return (Result);
}

LRESULT CALLBACK Win32MainWindowCallback(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{    
    LRESULT Result = 0;
    
    switch (Message)
    {
        case WM_SIZE:
            {
            } break;
        case WM_DESTROY:
            {
                GlobalRunning = false;
            } break;

        case WM_CLOSE:
            {
                GlobalRunning = false;
            } break;

        case WM_ACTIVATEAPP:
            {
                OutputDebugStringA("WM_ACTIVATEAPP\n");
            } break;

        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_KEYDOWN:
        case WM_KEYUP:
            {
                Assert("Keyboard input came in through a non-dispatch message!!!");
            } break;

        case WM_PAINT:
            {
                PAINTSTRUCT Paint;
                HDC DeviceContext = BeginPaint(Window, &Paint);
                int X = Paint.rcPaint.left;
                int Y = Paint.rcPaint.top;
                int Width = Paint.rcPaint.right - Paint.rcPaint.left;
                int Height = Paint.rcPaint.bottom - Paint.rcPaint.top;

                //win32_window_dimension Dimension = Win32GetWindowDimension(Window);
                //Win32DisplayBufferInWindow(&GlobalBackbuffer, DeviceContext, Dimension.Width, Dimension.Height);

                EndPaint(Window, &Paint);
                
            } break;
        default:
            {
                Result = DefWindowProc(Window, Message, WParam, LParam);
            } break;
    }

    return(Result);
}

internal void ProcessWindowMessages()
{
    MSG Message;
    while(PeekMessage(&Message, 0, 0, 0, PM_REMOVE))
    {
        switch(Message.message)
        {
            case WM_QUIT:
                {
                    GlobalRunning = false;
                } break;

            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP:
            case WM_KEYDOWN:
            case WM_KEYUP:
                {
                    u32 VKCode = (u32)Message.wParam;
                    bool IsDown = ((Message.lParam & (1 << 31)) == 0);
                    bool WasDown = ((Message.lParam & (1 << 30)) != 0);

                    if(IsDown != WasDown)
                    {
                        if (VKCode == VK_ESCAPE)
                        {
                            GlobalRunning = false;
                        }
                    }
                } break;

            default:
                {    
                    TranslateMessage(&Message);
                    DispatchMessageA(&Message);
                } break;
        }
    }
}

int CALLBACK WinMain(HINSTANCE Instance, HINSTANCE PrevInstance, LPSTR CommandeLine, int ShowCode)
{
    LARGE_INTEGER PerfCountFrequencyResult;
    QueryPerformanceFrequency(&PerfCountFrequencyResult);
    GlobalPerfCountFrequency = PerfCountFrequencyResult.QuadPart;
    
    UINT DesiredSchedulerMS = 1;
    bool SleepIsGranular = (timeBeginPeriod(DesiredSchedulerMS) == TIMERR_NOERROR);

    WNDCLASS WindowClass = {0};

    WindowClass.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    WindowClass.lpfnWndProc = Win32MainWindowCallback;
    WindowClass.hInstance = Instance;
    // WindowClass.hIcon;
    WindowClass.lpszClassName = "Win32SoundWindowClass";

    // TODO: How to reliably query this?
#define MonitorRefreshHz 60
#define GameUpdateHz (MonitorRefreshHz / 2)
#define FramesOfAudioLatency 3

    f32 TargetSecondsPerFrame = 1.0f / (f32)GameUpdateHz;

    if (RegisterClassA(&WindowClass))
    {
        // Window Class Registration successful, the rest of our WinMain
        // the rest of our WinMain
        HWND Window = CreateWindowExA(0,
                WindowClass.lpszClassName,
                "Win32 Sound",
                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                CW_USEDEFAULT,
                CW_USEDEFAULT,
                CW_USEDEFAULT,
                CW_USEDEFAULT,
                0,
                0,
                Instance,
                0);
        if (Window)
        {
            win32_sound_output SoundOutput = {};

            SoundOutput.SamplesPerSecond = 4000;
            SoundOutput.BytesPerSample = sizeof(s16) * 2;
            SoundOutput.SecondaryBufferSize = SoundOutput.SamplesPerSecond * SoundOutput.BytesPerSample;
            SoundOutput.LatencySampleCount = FramesOfAudioLatency * (SoundOutput.SamplesPerSecond / GameUpdateHz);

            Win32InitDSound(Window, SoundOutput.SamplesPerSecond, SoundOutput.SecondaryBufferSize);
            Win32ClearBuffer(&SoundOutput);
            GlobalSecondaryBuffer->Play(0, 0, DSBPLAY_LOOPING);

            s16 *Samples = (s16 *)VirtualAlloc(0, SoundOutput.SecondaryBufferSize, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE);

            LARGE_INTEGER LastCounter = Win32GetWallClock();

            DWORD LastPlayCursor = 0;
            bool SoundIsValid = false;

            GlobalRunning = true;

#if 0
            // NOTE(casey): This tests the PlayCursor/WriteCursor update frequency
            // On the Handmade Hero machine, it was 480 samples.
            ////////////////////////////////////////////////
            // START TEST TO DETERMINE SOUND CARD GRANULARITY
            ////////////////////////////////////////////////
            while (GlobalRunning)
            {
                DWORD PlayCursor;
                DWORD WriteCursor;
                GlobalSecondaryBuffer->GetCurrentPosition(&PlayCursor, &WriteCursor);

                char TextBuffer[256];
                _snprintf_s(TextBuffer, sizeof(TextBuffer),
                        "PC:%u WC:%u\n", PlayCursor, WriteCursor);
                OutputDebugStringA(TextBuffer);
            }
            ////////////////////////////////////////////////
            // END TEST TO DETERMINE SOUND CARD GRANULARITY
            ////////////////////////////////////////////////
#endif

            while (GlobalRunning) 
            {
                ProcessWindowMessages();

                // Sound test 
                DWORD ByteToLock = 0;
                DWORD TargetCursor = 0;
                DWORD BytesToWrite = 0;

                if(SoundIsValid)
                {
                    ByteToLock = (SoundOutput.RunningSampleIndex * SoundOutput.BytesPerSample) % SoundOutput.SecondaryBufferSize;
                    TargetCursor = ((LastPlayCursor + (SoundOutput.LatencySampleCount * SoundOutput.BytesPerSample))
                            % SoundOutput.SecondaryBufferSize);

                    TargetCursor = ((LastPlayCursor +
                                (SoundOutput.LatencySampleCount * SoundOutput.BytesPerSample)) % SoundOutput.SecondaryBufferSize);

                    if(ByteToLock > TargetCursor)
                    {
                        // Target cursor is behind
                        BytesToWrite = SoundOutput.SecondaryBufferSize - ByteToLock; // region 1
                        BytesToWrite += TargetCursor;                      // region 2
                    }
                    else
                    {
                        // Play cursor is in front
                        BytesToWrite = TargetCursor - ByteToLock;          // region 1
                    }
                }

                game_sound_output_buffer SoundBuffer = {};
                SoundBuffer.SamplesPerSecond = SoundOutput.SamplesPerSecond;
                SoundBuffer.SampleCount = BytesToWrite / SoundOutput.BytesPerSample;
                SoundBuffer.Samples = Samples;

                GameOutputSound(&SoundBuffer, 500);

                if(SoundIsValid)
                {
                    DWORD PlayCursor;
                    DWORD WriteCursor;
                    GlobalSecondaryBuffer->GetCurrentPosition(&PlayCursor, &WriteCursor);
                    char TextBuffer[256];
                    _snprintf_s(TextBuffer, sizeof(TextBuffer), "LPC:%u BTL:%u TC:%u BTW:%u - PC:%u WC:%u\n", 
                            LastPlayCursor, ByteToLock, TargetCursor, BytesToWrite,
                            PlayCursor, WriteCursor);
                    OutputDebugStringA(TextBuffer);

                    Win32FillSoundBuffer(&SoundOutput, ByteToLock, BytesToWrite, &SoundBuffer);
                }

                LARGE_INTEGER WorkCounter = Win32GetWallClock();
                f32 WorkSecondsElapsed = Win32GetSecondsElapsed(LastCounter, WorkCounter);

                f32 SecondsElapsedForFrame = WorkSecondsElapsed;

                if(SecondsElapsedForFrame < TargetSecondsPerFrame)
                {
                    if(SleepIsGranular)
                    {
                        DWORD SleepMS = (DWORD)(1000.0f * (TargetSecondsPerFrame - SecondsElapsedForFrame));
                        if(SleepMS > 0)
                        {
                            Sleep(SleepMS);
                        }
                    }

                    f32 TestSecondsElapsedForFrame = Win32GetSecondsElapsed(LastCounter, Win32GetWallClock());
                    if(TestSecondsElapsedForFrame < TargetSecondsPerFrame)
                    {
                        // TODO: Log missed sleep
                    }

                    while(SecondsElapsedForFrame < TargetSecondsPerFrame)
                    {

                        SecondsElapsedForFrame = Win32GetSecondsElapsed(LastCounter, Win32GetWallClock());
                    }
                }
                else
                {
                    // TODO: missed frame rate!!
                    char FPSLogBuffer[256];
                    f32 MsElapsedForFrame = 1000.0f * SecondsElapsedForFrame;
                    sprintf_s(FPSLogBuffer, sizeof(FPSLogBuffer), "Missed frame!!! -> %.02fms/f\n", MsElapsedForFrame );
                    OutputDebugStringA(FPSLogBuffer);
                }

                LARGE_INTEGER EndCounter = Win32GetWallClock();
                f32 MSPerFrame = 1000.0f * Win32GetSecondsElapsed(LastCounter, EndCounter);
                LastCounter = EndCounter;


                DWORD PlayCursor = 0;
                DWORD WriteCursor = 0;
                if(GlobalSecondaryBuffer->GetCurrentPosition(&PlayCursor, &WriteCursor) == DS_OK)
                {
                    LastPlayCursor = PlayCursor;
                    if(!SoundIsValid)
                    {
                        SoundOutput.RunningSampleIndex = WriteCursor / SoundOutput.BytesPerSample;
                        SoundIsValid = true;
                    }
                }
                else
                {
                    SoundIsValid = false;
                }

            }
        }
        else
        {
            // Window Creation failed! 
            // TODO(casey): Logging
        }
    }
    else
    {
        // Window Class Registration failed
        // TODO(casey): Logging
    }

    return (0);
}
