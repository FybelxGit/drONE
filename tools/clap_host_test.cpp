// Minimal CLAP host check: loads a .clap, creates its plug-in, runs audio (a held note for instruments,
// a test tone for effects), checks for sound / NaN, saves and restores state.
// build: g++ -std=c++17 -O1 -I<clap>/include tools/clap_host_test.cpp -ldl -o clap_host_test
// usage: clap_host_test <file.clap> [seconds]
#include <clap/clap.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#if defined(_WIN32)
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 static void* openLib (const char* p) { return (void*) LoadLibraryA (p); }
 static void* sym (void* h, const char* n) { return (void*) GetProcAddress ((HMODULE) h, n); }
#else
 #include <dlfcn.h>
 static void* openLib (const char* p) { return dlopen (p, RTLD_NOW | RTLD_LOCAL); }
 static void* sym (void* h, const char* n) { return dlsym (h, n); }
#endif

static const void* hostExt (const clap_host*, const char*) { return nullptr; }
static void hostNoop (const clap_host*) {}
static clap_host host { CLAP_VERSION, nullptr, "drONE clap test", "drONE", "", "1.0", hostExt, hostNoop, hostNoop, hostNoop };

// ---- event lists
struct InEvents
{
    std::vector<clap_event_note> notes;
    clap_input_events list { this, [] (const clap_input_events* l) -> uint32_t { return (uint32_t) ((InEvents*) l->ctx)->notes.size(); },
                             [] (const clap_input_events* l, uint32_t i) -> const clap_event_header* { return &((InEvents*) l->ctx)->notes[i].header; } };
};
static bool pushOut (const clap_output_events*, const clap_event_header*) { return true; }
static clap_output_events outEvents { nullptr, pushOut };

// ---- state streams
struct Buf { std::vector<uint8_t> d; size_t pos = 0; };
static int64_t writeS (const clap_ostream* s, const void* b, uint64_t n) { auto* B = (Buf*) s->ctx; B->d.insert (B->d.end(), (const uint8_t*) b, (const uint8_t*) b + n); return (int64_t) n; }
static int64_t readS (const clap_istream* s, void* b, uint64_t n)
{
    auto* B = (Buf*) s->ctx; const uint64_t k = std::min<uint64_t> (n, B->d.size() - B->pos);
    std::memcpy (b, B->d.data() + B->pos, k); B->pos += k; return (int64_t) k;
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: clap_host_test <file.clap> [seconds]\n"); return 2; }
    const double seconds = argc > 2 ? std::atof (argv[2]) : 4.0;
    std::string binary = argv[1];
#if defined(__APPLE__)
    {   // macOS: a .clap is a bundle, the code sits in Contents/MacOS/<name>
        std::string b = binary; while (! b.empty() && b.back() == '/') b.pop_back();
        std::string name = b.substr (b.find_last_of ('/') + 1); name = name.substr (0, name.rfind (".clap"));
        binary = b + "/Contents/MacOS/" + name;
    }
#endif
    void* lib = openLib (binary.c_str());
    if (! lib) { std::printf ("FAIL cannot load %s\n", argv[1]); return 1; }
    auto* entry = (const clap_plugin_entry*) sym (lib, "clap_entry");
    if (! entry || ! entry->init (argv[1])) { std::printf ("FAIL no clap_entry / init\n"); return 1; }
    auto* fac = (const clap_plugin_factory*) entry->get_factory (CLAP_PLUGIN_FACTORY_ID);
    if (! fac || fac->get_plugin_count (fac) < 1) { std::printf ("FAIL no plug-in in factory\n"); return 1; }
    auto* desc = fac->get_plugin_descriptor (fac, 0);
    bool instrument = false;
    std::string feats;
    for (const char* const* f = desc->features; f && *f; ++f) { feats += std::string (*f) + " "; if (! std::strcmp (*f, CLAP_PLUGIN_FEATURE_INSTRUMENT)) instrument = true; }
    std::printf ("plugin: %s  id: %s  version: %s\nfeatures: %s\n", desc->name, desc->id, desc->version, feats.c_str());

    auto* pl = fac->create_plugin (fac, &host, desc->id);
    if (! pl || ! pl->init (pl)) { std::printf ("FAIL create/init\n"); return 1; }
    auto* params = (const clap_plugin_params*) pl->get_extension (pl, CLAP_EXT_PARAMS);
    auto* state = (const clap_plugin_state*) pl->get_extension (pl, CLAP_EXT_STATE);
    auto* gui = (const clap_plugin_gui*) pl->get_extension (pl, CLAP_EXT_GUI);
    std::printf ("params: %u  state: %s  gui: %s\n", params ? params->count (pl) : 0, state ? "yes" : "no", gui ? "yes" : "no");

    const double sr = 48000; const uint32_t bs = 512;
    if (! pl->activate (pl, sr, 32, bs) || ! pl->start_processing (pl)) { std::printf ("FAIL activate\n"); return 1; }

    std::vector<float> inL (bs), inR (bs), outL (bs), outR (bs);
    float* inPtr[2] = { inL.data(), inR.data() }; float* outPtr[2] = { outL.data(), outR.data() };
    clap_audio_buffer in { inPtr, nullptr, 2, 0, 0 }, out { outPtr, nullptr, 2, 0, 0 };
    InEvents ev;
    double peak = 0, sum = 0; long n = 0; bool bad = false; double phase = 0;
    const long blocks = (long) (seconds * sr / bs);
    for (long b = 0; b < blocks; ++b)
    {
        ev.notes.clear();
        if (instrument && b == 0)
        {
            clap_event_note on { { sizeof (clap_event_note), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0 }, -1, 0, 0, 48, 0.8 };
            ev.notes.push_back (on);
        }
        for (uint32_t i = 0; i < bs; ++i)
        {
            const float v = (! instrument && b * bs < (long) (sr * 1.5)) ? 0.3f * (float) std::sin (phase) : 0.0f;
            phase += 2.0 * 3.14159265358979 * 220.0 / sr; inL[i] = inR[i] = v;
        }
        clap_process pr {};
        pr.steady_time = b * bs; pr.frames_count = bs;
        pr.audio_inputs = instrument ? nullptr : &in; pr.audio_inputs_count = instrument ? 0 : 1;
        pr.audio_outputs = &out; pr.audio_outputs_count = 1;
        pr.in_events = &ev.list; pr.out_events = &outEvents;
        if (pl->process (pl, &pr) == CLAP_PROCESS_ERROR) { std::printf ("FAIL process error\n"); return 1; }
        for (uint32_t i = 0; i < bs; ++i)
            for (float v : { outL[i], outR[i] })
            {
                if (! std::isfinite (v)) bad = true;
                peak = std::max (peak, (double) std::fabs (v)); sum += v * v; ++n;
            }
    }
    const double rms = std::sqrt (sum / (double) n);
    std::printf ("audio: %.1f s  peak %.3f  rms %.1f dBFS  %s\n", seconds, peak, 20 * std::log10 (rms + 1e-12), bad ? "NaN/Inf!" : "clean");

    bool stateOk = true;
    if (state)
    {
        Buf b1; clap_ostream os { &b1, writeS };
        stateOk = state->save (pl, &os) && ! b1.d.empty();
        Buf b2 { b1.d, 0 }; clap_istream is { &b2, readS };
        stateOk = stateOk && state->load (pl, &is);
        Buf b3; clap_ostream os3 { &b3, writeS };
        stateOk = stateOk && state->save (pl, &os3);
        std::printf ("state: %zu bytes, round trip %s\n", b1.d.size(), stateOk ? (b1.d == b3.d ? "identical" : "ok (re-serialised)") : "FAILED");
    }
    pl->stop_processing (pl); pl->deactivate (pl); pl->destroy (pl);
    entry->deinit();
    const bool pass = ! bad && peak > 1e-4 && peak < 4.0 && stateOk;
    std::printf ("%s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
