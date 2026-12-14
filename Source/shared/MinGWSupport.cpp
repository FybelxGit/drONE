// Only for Windows builds made with MinGW (cross builds from Linux): GUIDs that MSVC takes from
// its own libraries.
#if defined (__MINGW32__)
 #include <initguid.h>
 #include <windows.h>
 #include <mmreg.h>
 #include <ks.h>
 #include <ksmedia.h>
DEFINE_GUID (CLSID_SpVoice, 0x96749377, 0x3391, 0x11D2, 0x9E, 0xE3, 0x00, 0xC0, 0x4F, 0x79, 0x73, 0x96);
#endif
