// Only for the emulator test. The emulator of an x86-64 computer runs an arm64 build by
// translation, and Blood 0.0.30 then takes the processor for an x86-64 one and cannot open
// Android's certificate folder (anomalyco/blood#3381): it asks getauxval(AT_PLATFORM). This answers
// for the processor the library is built for. A phone is not translated and needs none of this.
#if defined(__ANDROID__) && defined(__aarch64__)
#include <dlfcn.h>
#include <sys/auxv.h>

__attribute__((visibility("hidden")))
unsigned long getauxval(unsigned long type) {
    if (type == AT_PLATFORM) return (unsigned long)"aarch64";
    unsigned long (*real)(unsigned long) = (unsigned long (*)(unsigned long))dlsym(RTLD_NEXT, "getauxval");
    return real ? real(type) : 0;
}
#else
typedef int translated_is_for_arm64_android_only;
#endif
