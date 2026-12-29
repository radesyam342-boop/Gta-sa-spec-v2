#include <mod/amlmod.h>
#include <sys/system_properties.h>
#include <GLES2/gl2.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

MYMOD(net.custom.sysspecs, SystemSpecs, 1.0, You)

typedef unsigned short GxtChar;
static void (*AsciiToGxtChar)(const char*, GxtChar*);
static void (*AddMessage)(const char*, GxtChar*, unsigned int, unsigned short, bool);
static GxtChar gxt[512];   // the game keeps this pointer, so it must be static

static void Prop(const char* key, char* out)
{
    if(__system_property_get(key, out) <= 0) snprintf(out, PROP_VALUE_MAX, "?");
}

// Put your sound file here
#define SOUND_FILE "/storage/emulated/0/Android/data/com.rockstargames.gtasa/mods/specs.mp3"

static SLPlayItf player;

static void LoadSound()
{
    int fd = open(SOUND_FILE, O_RDONLY);
    if(fd < 0) return;   // no file, no sound

    SLObjectItf engineObj, mixObj, playerObj;
    SLEngineItf engine;
    if(slCreateEngine(&engineObj, 0, NULL, 0, NULL, NULL) != SL_RESULT_SUCCESS) return;
    if((*engineObj)->Realize(engineObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;
    if((*engineObj)->GetInterface(engineObj, SL_IID_ENGINE, &engine) != SL_RESULT_SUCCESS) return;
    if((*engine)->CreateOutputMix(engine, &mixObj, 0, NULL, NULL) != SL_RESULT_SUCCESS) return;
    if((*mixObj)->Realize(mixObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;

    SLDataLocator_AndroidFD file = { SL_DATALOCATOR_ANDROIDFD, fd, 0, SL_DATALOCATOR_ANDROIDFD_USE_FILE_SIZE };
    SLDataFormat_MIME format = { SL_DATAFORMAT_MIME, NULL, SL_CONTAINERTYPE_UNSPECIFIED };
    SLDataSource source = { &file, &format };
    SLDataLocator_OutputMix out = { SL_DATALOCATOR_OUTPUTMIX, mixObj };
    SLDataSink sink = { &out, NULL };

    if((*engine)->CreateAudioPlayer(engine, &playerObj, &source, &sink, 0, NULL, NULL) != SL_RESULT_SUCCESS) return;
    if((*playerObj)->Realize(playerObj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) return;
    (*playerObj)->GetInterface(playerObj, SL_IID_PLAY, &player);
}

static void PlaySound()
{
    if(!player) return;
    (*player)->SetPlayState(player, SL_PLAYSTATE_STOPPED);   // rewind
    (*player)->SetPlayState(player, SL_PLAYSTATE_PLAYING);
}

static void ShowSpecs()
{
    char brand[PROP_VALUE_MAX], model[PROP_VALUE_MAX], ver[PROP_VALUE_MAX], chip[PROP_VALUE_MAX];
    Prop("ro.product.brand", brand);
    Prop("ro.product.model", model);
    Prop("ro.build.version.release", ver);
    Prop("ro.board.platform", chip);

    long total = 0, avail = 0;
    char line[128];
    if(FILE* f = fopen("/proc/meminfo", "r"))
    {
        while(fgets(line, sizeof(line), f))
        {
            sscanf(line, "MemTotal: %ld", &total);
            sscanf(line, "MemAvailable: %ld", &avail);
        }
        fclose(f);
    }

    const char* gpu = (const char*)glGetString(GL_RENDERER);
    char text[400];
    snprintf(text, sizeof(text),
        "~y~Phone: ~w~%s %s~n~~y~Android: ~w~%s~n~~y~Chipset: ~w~%s~n~~y~CPU cores: ~w~%ld~n~~y~GPU: ~w~%s~n~~y~RAM: ~w~%ld MB free / %ld MB",
        brand, model, ver, chip, sysconf(_SC_NPROCESSORS_CONF),
        gpu ? gpu : "?", avail / 1024, total / 1024);

    AsciiToGxtChar(text, gxt);
    AddMessage("SPECS", gxt, 10000, 0, false);
    PlaySound();
}

DECL_HOOKv(GameProcess)
{
    GameProcess();
    static time_t next = 0;
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if(now.tv_sec >= next)
    {
        ShowSpecs();
        next = now.tv_sec + 60;   // show again every 60 seconds
    }
}

extern "C" void OnModLoad()
{
    void* game = aml->GetLibHandle("libGTASA.so");
    if(!game) return;
    LoadSound();
    AsciiToGxtChar = (decltype(AsciiToGxtChar))aml->GetSym(game, "_Z14AsciiToGxtCharPKcPt");
    AddMessage = (decltype(AddMessage))aml->GetSym(game, "_ZN9CMessages15AddMessageJumpQEPKcPtjtb");
    uintptr_t process = aml->GetSym(game, "_ZN5CGame7ProcessEv");
    if(AsciiToGxtChar && AddMessage && process) HOOK(GameProcess, process);
}
