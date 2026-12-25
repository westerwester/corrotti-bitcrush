// =============================================================================
//  CORROTTI BITCRUSH - FactoryPresets.cpp
// =============================================================================
#include "FactoryPresets.h"
#include "ParamSpecs.h"

#include <cctype>
#include <cstdlib>

namespace corrotti
{
namespace
{
    const char* const kCategories[] = {
        "Init", "Retro Gaming", "8-Bit", "Glitch", "Hyperpop", "Digicore", "Industrial",
        "Experimental", "Lo-Fi", "Extreme Destruction", "Subtle Digital Texture"
    };

    // NOTE: values are real units. rate/cutoffs in Hz, drive/output in dB, amounts in %.
    const FactoryPreset kPresets[] = {
        // ------------------------------------------------------------------ INIT
        { "Init - Clean", "Init", "init default clean neutral", "" },

        // ------------------------------------------------------------------ RETRO GAMING
        { "Pocket Handheld", "Retro Gaming", "8-bit leads game console handheld",
          "bits=4; qmode=Mid-Rise; rate=16384; interp=Hold; drive=4; drvmode=Soft Sat;"
          "poston=on; posttype=LP; postcut=7000; postres=15; output=-2" },
        { "Cartridge Hero", "Retro Gaming", "8-bit leads chiptune cartridge",
          "bits=6; qmode=Round; rate=22050; drive=6; drvmode=Hard Sat; gnoise=6;"
          "poston=on; postcut=11000; postres=8; output=-3" },
        { "16-Bit Console Warm", "Retro Gaming", "retro drums warm console 16-bit sample",
          "bits=12; rate=32000; interp=Cubic; aa=on; drive=3; drvmode=Analog;"
          "poston=on; postcut=8500; postres=10" },
        { "Arcade Cabinet 87", "Retro Gaming", "retro drums arcade 80s",
          "bits=8; rate=18000; dsmode=Aggressive; drive=9; drvmode=Hard Sat; gnoise=10;"
          "preon=on; pretype=HP; precut=80; poston=on; postcut=9000; output=-4" },
        { "FM Console DAC", "Retro Gaming", "digital bass aggressive synths fm 9-bit",
          "bits=9; qmode=Truncate; rate=26000; drive=5; drvmode=Digital OD;"
          "poston=on; postcut=13000; output=-3" },
        { "Power-Up Zap SFX", "Retro Gaming", "video game sfx zap laser sweep",
          "bits=4; qmode=Mid-Rise; rate=11025; l1sync=on; l1div=1/16; l1wave=Saw; m1rate=70;"
          "gpitch=25; gdiv=1/16; drive=3; drvmode=Hard Sat; output=-3" },
        { "Coin Blip SFX", "Retro Gaming", "video game sfx blip coin arp",
          "bits=3; qmode=Mid-Rise; rate=22050; l1sync=on; l1div=1/32; l1wave=Square; m1bits=25;"
          "m1rate=35; poston=on; postcut=9000; output=-4" },
        { "Game Over Tape-Stop", "Retro Gaming", "video game sfx game over tape stop transition",
          "bits=6; rate=11025; grandom=65; gpitch=45; gsync=on; gdiv=1/4; mix=100;"
          "poston=on; postcut=8000; output=-2" },

        // ------------------------------------------------------------------ 8-BIT
        { "8-Bit Lead Classic", "8-Bit", "8-bit leads classic chiptune",
          "bits=8; qmode=Round; rate=22050; interp=Hold; output=-1" },
        { "Square Soul 1-Bit", "8-Bit", "8-bit leads 1-bit square buzz",
          "bits=1; qmode=Mid-Rise; preon=on; pretype=LP; precut=3000; preres=0;"
          "poston=on; postcut=6000; mix=85; output=-8" },
        { "Chiptune Drums", "8-Bit", "retro drums 8-bit noise snare",
          "bits=5; qmode=Mid-Rise; rate=11025; drive=6; drvmode=Hard Sat; gnoise=25;"
          "preon=on; pretype=HP; precut=60; poston=on; postcut=10000; output=-4" },
        { "Pixel Bass", "8-Bit", "digital bass 8-bit mono sub",
          "bits=6; rate=8000; interp=Hold; drive=8; drvmode=Soft Sat; preon=on; pretype=LP;"
          "precut=2000; preres=20; poston=on; postcut=4000; width=0; output=-3" },
        { "Tracker Sample 8-Bit", "8-Bit", "tracker sample lofi 8-bit drums",
          "bits=8; qmode=Floor 2C; rate=16726; interp=Linear; poston=on; postcut=7000" },

        // ------------------------------------------------------------------ GLITCH
        { "Glitch Transition Riser", "Glitch", "glitch transitions riser build stutter",
          "bits=10; rate=22050; gstutter=70; gpitch=40; grandom=35; gsync=on; gdiv=1/16;"
          "l1sync=on; l1div=1/1; l1wave=Saw; m1rate=-60; m1bits=-20; output=-2" },
        { "Buffer Overflow", "Glitch", "glitch transitions corrupt data crash",
          "bits=7; rate=32000; gcorrupt=55; ghold=30; gflip=25; gsync=on; gdiv=1/32; output=-3" },
        { "Stutter Machine", "Glitch", "glitch transitions stutter drums repeat",
          "bits=12; gstutter=85; gsync=on; gdiv=1/8" },
        { "Broken CD Skip", "Glitch", "glitch skip cd hold",
          "bits=14; rate=32000; ghold=70; gstutter=25; gsync=on; gdiv=1/16" },
        { "Packet Loss Vox", "Glitch", "glitch vocals packet loss call",
          "bits=10; rate=24000; gcorrupt=45; grandom=20; gsync=on; gdiv=1/32;"
          "preon=on; pretype=HP; precut=150" },

        // ------------------------------------------------------------------ HYPERPOP
        { "Angel Static (HP Vox)", "Hyperpop", "hyperpop vocals angel static wide",
          "bits=7; qmode=Mu-Law; rate=24000; drive=6; drvmode=Soft Sat; preon=on; pretype=HP;"
          "precut=180; poston=on; postcut=14000; mix=55; width=140; jitter=5; autogain=on" },
        { "Sugar Crush Vocal", "Hyperpop", "hyperpop vocals sugar crush stutter",
          "bits=6; rate=18000; interp=Linear; drive=9; drvmode=Soft Sat; preon=on; pretype=HP;"
          "precut=200; mix=45; width=150; gstutter=12; gsync=on; gdiv=1/16; autogain=on" },
        { "Hyper Lead Shred", "Hyperpop", "8-bit leads aggressive synths hyperpop lead",
          "bits=5; rate=32000; drive=10; drvmode=Digital OD; poston=on; postcut=12000; postres=30;"
          "mix=80; width=130; l1rate=6; l1wave=Sine; m1bits=15; output=-4" },
        { "Bubblegum Bitpop", "Hyperpop", "hyperpop synths bubblegum bitpop",
          "bits=8; qmode=Mid-Rise; rate=22050; drive=4; drvmode=Soft Sat; mix=70;"
          "poston=on; postcut=15000; l1sync=on; l1div=1/16; l1wave=Random; m1rate=20" },
        { "Glitter Grenade", "Hyperpop", "hyperpop aggressive synths glitter float",
          "bits=4; qmode=Float; rate=16000; drive=12; drvmode=Hard Sat; gflip=20; gstutter=20;"
          "gsync=on; gdiv=1/16; mix=65; autogain=on" },

        // ------------------------------------------------------------------ DIGICORE
        { "Digicore Vox Shimmer", "Digicore", "digicore vocals hyperpop vocals shimmer",
          "bits=9; qmode=Float; rate=28000; interp=Cubic; mix=50; jitter=12; width=160;"
          "preon=on; pretype=HP; precut=160; l2sync=on; l2div=1/8; l2wave=Random; m2bits=-10" },
        { "Server Room Bass", "Digicore", "digital bass digicore server",
          "bits=6; rate=11025; drive=12; drvmode=Analog; preon=on; pretype=LP; precut=900;"
          "preres=25; poston=on; postcut=3000; width=0; autogain=on" },
        { "Discord Ping Synth", "Digicore", "digicore synths ping pluck",
          "bits=5; qmode=Mid-Rise; rate=20000; drive=6; drvmode=Digital OD; poston=on;"
          "postcut=9000; postres=35; l1rate=0.3; l1wave=Sine; m1post=40; output=-4" },
        { "Laptop Mic Crush", "Digicore", "distorted vocals lofi digicore laptop mic",
          "bits=10; rate=12000; interp=Linear; aa=on; dither=TPDF; preon=on; pretype=HP;"
          "precut=300; poston=on; postcut=5000; gnoise=15; jitter=8; mix=80" },
        { "Night Drive 2000", "Digicore", "digicore texture night feedback wide",
          "bits=11; rate=32000; mix=60; feedback=25; fbtime=120; width=150; poston=on;"
          "postcut=11000; l2rate=0.2; l2wave=Triangle; m2rate=-25" },

        // ------------------------------------------------------------------ INDUSTRIAL
        { "Factory Press", "Industrial", "retro drums industrial aggressive press",
          "bits=4; qmode=Truncate; rate=9000; dsmode=Aggressive; drive=18; drvmode=Hard Sat;"
          "preon=on; pretype=HP; precut=60; poston=on; postcut=6000; postres=20; autogain=on" },
        { "Rust Grinder", "Industrial", "aggressive synths industrial grinder",
          "bits=5; rate=6000; drive=6; drvmode=Extreme; gcorrupt=15; gsync=on; gdiv=1/16;"
          "poston=on; postcut=4500; mix=85; autogain=on" },
        { "Steel Bass Crusher", "Industrial", "digital bass industrial steel",
          "bits=6; qmode=Floor 2C; rate=14000; drive=18; drvmode=Analog; preon=on; pretype=LP;"
          "precut=1500; poston=on; postcut=2800; postres=30; width=0; autogain=on" },
        { "Distorted Megaphone", "Industrial", "distorted vocals industrial megaphone",
          "bits=6; qmode=Mu-Law; rate=8000; drive=14; drvmode=Hard Sat; preon=on; pretype=BP;"
          "precut=1800; preres=30; poston=on; posttype=HP; postcut=400; autogain=on" },

        // ------------------------------------------------------------------ EXPERIMENTAL
        { "Feedback Ghosts", "Experimental", "experimental feedback texture ghosts",
          "bits=9; rate=18000; feedback=70; fbtime=180; poston=on; postcut=7000; postres=20;"
          "mix=55; width=170; l1rate=0.1; l1wave=Sine; m1rate=30" },
        { "Mantissa Dreams", "Experimental", "experimental float mantissa dreams",
          "bits=2; qmode=Float; rate=32000; interp=Cubic; mix=60; poston=on; postcut=10000;"
          "l1rate=0.25; l1wave=Triangle; m1bits=30" },
        { "Clock Drift", "Experimental", "experimental jitter stereo drift",
          "bits=12; rate=9000; jitter=65; interp=Cubic; mix=70; l2rate=2; l2wave=Random;"
          "m2jitter=30; link=off; offset=35" },
        { "Why You Can See Me", "Experimental", "experimental haunted signature corrotti",
          "bits=6; qmode=Mu-Law; rate=12000; jitter=20; gpitch=25; grandom=20; gsync=on; gdiv=1/8;"
          "feedback=35; fbtime=250; mix=60; width=180; poston=on; postcut=9000;"
          "l1sync=on; l1div=1/8; l1wave=Random; m1bits=-25" },
        { "M/S Fracture", "Experimental", "experimental stereo mid side fracture",
          "stmode=M/S; link=off; offset=50; bits=7; rate=16000; gstutter=25; gsync=on; gdiv=1/16;"
          "width=160; mix=75" },

        // ------------------------------------------------------------------ LO-FI
        { "Dusty Sampler 12-Bit", "Lo-Fi", "retro drums lofi sampler 12-bit dusty",
          "bits=12; rate=26040; interp=Hold; drive=4; drvmode=Analog; poston=on; postcut=12000" },
        { "Cassette Phone", "Lo-Fi", "distorted vocals lofi telephone phone",
          "bits=8; qmode=Mu-Law; rate=8000; interp=Linear; aa=on; dither=TPDF; preon=on;"
          "pretype=HP; precut=300; poston=on; postcut=3400; autogain=on" },
        { "Tape Deck Digital", "Lo-Fi", "lofi wow tape warble",
          "bits=10; rate=22050; interp=Cubic; jitter=10; poston=on; postcut=9000;"
          "l1rate=0.5; l1wave=Sine; m1rate=4" },
        { "Bedroom Beat Crush", "Lo-Fi", "retro drums lofi bedroom beat",
          "bits=10; rate=16000; aa=on; drive=6; drvmode=Soft Sat; poston=on; postcut=8000;"
          "mix=70; autogain=on" },
        { "Old Web Radio", "Lo-Fi", "lofi radio vocals stream",
          "bits=8; rate=11025; dither=Shaped; interp=Linear; preon=on; pretype=HP; precut=250;"
          "poston=on; postcut=4500; gnoise=5; gcorrupt=8; gsync=on; gdiv=1/4" },

        // ------------------------------------------------------------------ EXTREME DESTRUCTION
        { "Total Annihilation", "Extreme Destruction", "extreme aggressive annihilation",
          "bits=2; rate=3000; dsmode=Aggressive; drive=12; drvmode=Extreme; jitter=30; gflip=40;"
          "gcorrupt=35; gsync=on; gdiv=1/16; poston=on; postcut=8000; autogain=on; output=-6" },
        { "1-Bit Apocalypse", "Extreme Destruction", "extreme 1-bit apocalypse square",
          "bits=1; qmode=Mid-Rise; rate=4000; drive=20; drvmode=Hard Sat; jitter=15;"
          "poston=on; postcut=5000; output=-10" },
        { "Speaker Killer", "Extreme Destruction", "extreme aggressive synths speaker",
          "bits=3; qmode=Floor 2C; rate=7000; drive=24; drvmode=Digital OD; feedback=45; fbtime=15;"
          "poston=on; posttype=HP; postcut=150; autogain=on" },
        { "Data Moshpit", "Extreme Destruction", "extreme glitch data mosh",
          "bits=4; rate=12000; gcorrupt=80; gflip=50; ghold=40; gpitch=30; gsync=on; gdiv=1/32;"
          "drive=4; drvmode=Extreme; autogain=on" },
        { "Screaming Feedback", "Extreme Destruction", "extreme feedback scream resonant",
          "bits=5; rate=9000; feedback=90; fbtime=8; poston=on; posttype=BP; postcut=1200;"
          "postres=60; drive=10; drvmode=Hard Sat; mix=70; output=-6" },

        // ------------------------------------------------------------------ SUBTLE DIGITAL TEXTURE
        { "Subtle 12-Bit Grain", "Subtle Digital Texture", "subtle texture grain",
          "bits=12; dither=TPDF; mix=40" },
        { "Digital Air", "Subtle Digital Texture", "subtle texture vocals air",
          "bits=14; rate=30000; interp=Cubic; aa=on; mix=35; width=120" },
        { "Sparkle Dust", "Subtle Digital Texture", "subtle sparkle highs",
          "bits=10; dither=Shaped; gnoise=4; mix=30; width=130; poston=on; posttype=HP;"
          "postcut=3000; postres=0" },
        { "Glue Crush", "Subtle Digital Texture", "subtle bus glue parallel",
          "bits=11; qmode=Mu-Law; rate=36000; drive=3; drvmode=Analog; mix=25; autogain=on" },
        { "Ghost Layer", "Subtle Digital Texture", "subtle texture ambient ghost",
          "bits=7; rate=14000; mix=15; width=180; l1rate=0.15; l1wave=Sine; m1bits=20;"
          "poston=on; postcut=8000" },
    };

    constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));

    std::string trim (const std::string& s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace ((unsigned char) s[a])) ++a;
        while (b > a && std::isspace ((unsigned char) s[b - 1])) --b;
        return s.substr (a, b - a);
    }

    bool isNumber (const std::string& s)
    {
        if (s.empty()) return false;
        char* end = nullptr;
        std::strtod (s.c_str(), &end);
        return end != nullptr && *end == 0;
    }
}

int numFactoryPresets() noexcept { return kNumPresets; }

const FactoryPreset& factoryPreset (int i) noexcept
{
    return kPresets[i < 0 ? 0 : (i >= kNumPresets ? kNumPresets - 1 : i)];
}

int numFactoryCategories() noexcept { return (int) (sizeof (kCategories) / sizeof (kCategories[0])); }
const char* factoryCategory (int i) noexcept
{
    const int n = numFactoryCategories();
    return kCategories[i < 0 ? 0 : (i >= n ? n - 1 : i)];
}

void setPresetDefaults (float* values) noexcept
{
    for (int i = 0; i < kNumParams; ++i)
        if (spec (i).inPresets)
            values[i] = spec (i).defaultValue;
}

bool parsePresetData (const char* data, float* values, std::string* errorOut)
{
    bool ok = true;
    const std::string all = data != nullptr ? data : "";
    size_t start = 0;
    while (start <= all.size())
    {
        size_t end = all.find (';', start);
        if (end == std::string::npos) end = all.size();
        const std::string item = trim (all.substr (start, end - start));
        start = end + 1;
        if (item.empty()) continue;

        const size_t eq = item.find ('=');
        if (eq == std::string::npos) { ok = false; if (errorOut) *errorOut += "missing '=' in '" + item + "'\n"; continue; }

        const std::string id  = trim (item.substr (0, eq));
        const std::string val = trim (item.substr (eq + 1));
        const int idx = indexOf (id);
        if (idx < 0) { ok = false; if (errorOut) *errorOut += "unknown id '" + id + "'\n"; continue; }

        const auto& s = spec (idx);
        if (s.type == ParamType::Choice && ! isNumber (val))
        {
            bool found = false;
            std::string lv;
            for (char c : val) lv += (char) std::tolower ((unsigned char) c);
            for (int k = 0; k < s.numChoices; ++k)
            {
                std::string lc;
                for (const char* p = s.choices[k]; *p != 0; ++p) lc += (char) std::tolower ((unsigned char) *p);
                if (lc == lv) { values[idx] = (float) k; found = true; break; }
            }
            if (! found) { ok = false; if (errorOut) *errorOut += "bad choice '" + val + "' for '" + id + "'\n"; }
            continue;
        }
        if (s.type == ParamType::Bool && ! isNumber (val))
        {
            if (val == "on" || val == "ON" || val == "true") values[idx] = 1.0f;
            else if (val == "off" || val == "OFF" || val == "false") values[idx] = 0.0f;
            else { ok = false; if (errorOut) *errorOut += "bad bool '" + val + "' for '" + id + "'\n"; }
            continue;
        }
        if (! isNumber (val)) { ok = false; if (errorOut) *errorOut += "bad number '" + val + "' for '" + id + "'\n"; continue; }

        const float v = (float) std::atof (val.c_str());
        if (v < s.minValue - 1.0e-3f || v > s.maxValue + 1.0e-3f)
        {
            ok = false;
            if (errorOut) *errorOut += "out of range '" + val + "' for '" + id + "'\n";
        }
        values[idx] = snapToLegal (idx, v);
    }
    return ok;
}

} // namespace corrotti
