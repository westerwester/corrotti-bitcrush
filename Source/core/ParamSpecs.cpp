// =============================================================================
//  CORROTTI BITCRUSH - ParamSpecs.cpp
// =============================================================================
#include "ParamSpecs.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace corrotti
{
namespace
{
    const char* const kQModes[]     = { "Round", "Mid-Rise", "Truncate", "Floor 2C", "Mu-Law", "Float" };
    const char* const kDither[]     = { "Off", "Rect", "TPDF", "Gauss", "Shaped" };
    const char* const kDsModes[]    = { "Classic", "Aggressive" };
    const char* const kInterp[]     = { "Hold", "Linear", "Cubic" };
    const char* const kDriveModes[] = { "Clean", "Soft Sat", "Hard Sat", "Analog", "Digital OD", "Extreme" };
    const char* const kFiltTypes[]  = { "LP", "HP", "BP" };
    const char* const kStereo[]     = { "L/R", "M/S" };
    const char* const kOS[]         = { "1x", "2x", "4x", "8x" };
    const char* const kWaves[]      = { "Sine", "Triangle", "Square", "Saw", "Random" };

    struct Div { const char* name; double beats; };
    const Div kDivs[] = {
        { "1/64", 0.0625 }, { "1/32", 0.125 },     { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 },
        { "1/16D", 0.375 }, { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 },         { "1/8D", 0.75 },
        { "1/4T", 2.0 / 3.0 }, { "1/4", 1.0 },     { "1/4D", 1.5 },        { "1/2T", 4.0 / 3.0 },
        { "1/2", 2.0 },     { "1/2D", 3.0 },       { "1/1", 4.0 },         { "2/1", 8.0 },
        { "4/1", 16.0 }
    };
    constexpr int kNumDivs = (int) (sizeof (kDivs) / sizeof (kDivs[0]));
    const char* const kDivNames[kNumDivs] = {
        "1/64", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T",
        "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1/1", "2/1", "4/1"
    };

    const float kSnapBits[] = { 1, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 24, 32 };

    constexpr ParamSpec F (const char* id, const char* name, float mn, float mx, float def,
                           Scale sc, float centre, Unit u, const char* tip,
                           bool inPresets = true, bool rnd = true)
    {
        return { id, name, ParamType::Float, mn, mx, def, sc, centre, u, nullptr, 0, tip, inPresets, rnd };
    }

    template <int N>
    constexpr ParamSpec C (const char* id, const char* name, const char* const (&ch)[N], int def,
                           const char* tip, bool inPresets = true, bool rnd = true)
    {
        return { id, name, ParamType::Choice, 0.0f, (float) (N - 1), (float) def, Scale::Linear, 0.0f,
                 Unit::None, ch, N, tip, inPresets, rnd };
    }

    constexpr ParamSpec B (const char* id, const char* name, bool def, const char* tip,
                           bool inPresets = true, bool rnd = true)
    {
        return { id, name, ParamType::Bool, 0.0f, 1.0f, def ? 1.0f : 0.0f, Scale::Linear, 0.0f,
                 Unit::None, nullptr, 0, tip, inPresets, rnd };
    }

    ParamSpec divChoice (const char* id, const char* name, int def, const char* tip)
    {
        return { id, name, ParamType::Choice, 0.0f, (float) (kNumDivs - 1), (float) def, Scale::Linear, 0.0f,
                 Unit::None, kDivNames, kNumDivs, tip, true, true };
    }

    const std::array<ParamSpec, kNumParams>& table()
    {
        static const std::array<ParamSpec, kNumParams> t = {{
            // ---------------------------------------------------------------- crush core
            F ("bits", "Bit Depth", 1.0f, 32.0f, 32.0f, Scale::Skew, 8.0f, Unit::Bits,
               "Risoluzione del quantizzatore. Valori frazionari = crush progressivo e musicale."),
            C ("qmode", "Quantize Mode", kQModes, 0,
               "Curva di quantizzazione: Round, Mid-Rise (1 bit = onda quadra), Truncate (dead-zone), "
               "Floor 2C (complemento a due), Mu-Law (compander telefonico), Float (mantissa ridotta)."),
            B ("bitsnap", "Bit Snap", false,
               "Aggancia la profondita' ai valori classici 1-2-3-4-5-6-8-10-12-16-20-24-32 bit."),
            C ("dither", "Dither", kDither, 0,
               "Dither prima della quantizzazione: Rectangular, Triangular (TPDF), Gaussian o Noise Shaping."),
            F ("rate", "Sample Rate", 20.0f, 192000.0f, 192000.0f, Scale::Log, 0.0f, Unit::Hz,
               "Frequenza di campionamento ridotta (Hz). FULL = nessuna riduzione."),
            C ("dsmode", "Downsample Mode", kDsModes, 0,
               "Classic: clock frazionario preciso. Aggressive: periodo intero, nessuna correzione (piu' sporco)."),
            C ("interp", "Interpolation", kInterp, 0,
               "Ricostruzione tra i campioni ridotti: Hold (gradini), Linear o Cubic."),
            B ("aa", "Anti-Alias", false,
               "Filtro anti-aliasing prima del decimatore: riduzione del sample rate piu' morbida."),
            F ("jitter", "Jitter", 0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Instabilita' del clock di campionamento (periodo casuale + deriva)."),
            // ---------------------------------------------------------------- drive
            F ("drive", "Drive", 0.0f, 36.0f, 0.0f, Scale::Linear, 0.0f, Unit::Db,
               "Guadagno di ingresso che spinge il segnale nel crusher."),
            C ("drvmode", "Drive Mode", kDriveModes, 0,
               "Carattere della saturazione: Clean, Soft, Hard, Analog (asimmetrica), Digital OD (wavefold), Extreme (overflow)."),
            // ---------------------------------------------------------------- filters
            B ("preon", "Pre Filter", false, "Attiva il filtro prima del bitcrusher."),
            C ("pretype", "Pre Type", kFiltTypes, 1, "Tipo del pre-filtro: Low-pass, High-pass, Band-pass."),
            F ("precut", "Pre Cutoff", 20.0f, 20000.0f, 120.0f, Scale::Log, 0.0f, Unit::Hz, "Frequenza di taglio del pre-filtro."),
            F ("preres", "Pre Resonance", 0.0f, 100.0f, 10.0f, Scale::Linear, 0.0f, Unit::Percent, "Risonanza del pre-filtro."),
            B ("poston", "Post Filter", false, "Attiva il filtro dopo il bitcrusher."),
            C ("posttype", "Post Type", kFiltTypes, 0, "Tipo del post-filtro: Low-pass, High-pass, Band-pass."),
            F ("postcut", "Post Cutoff", 20.0f, 20000.0f, 12000.0f, Scale::Log, 0.0f, Unit::Hz, "Frequenza di taglio del post-filtro."),
            F ("postres", "Post Resonance", 0.0f, 100.0f, 10.0f, Scale::Linear, 0.0f, Unit::Percent, "Risonanza del post-filtro."),
            // ---------------------------------------------------------------- feedback
            F ("feedback", "Feedback", 0.0f, 95.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Reinserisce il segnale processato nel circuito (loop limitato e stabile)."),
            F ("fbtime", "Feedback Time", 1.0f, 500.0f, 40.0f, Scale::Log, 0.0f, Unit::Ms, "Ritardo del loop di feedback."),
            // ---------------------------------------------------------------- stereo
            C ("stmode", "Stereo Mode", kStereo, 0, "Elaborazione Left/Right oppure Mid/Side."),
            B ("link", "Stereo Link", true,
               "ON: i due canali condividono clock, jitter e glitch. OFF: elaborazione L/R indipendente."),
            F ("width", "Stereo Width", 0.0f, 200.0f, 100.0f, Scale::Linear, 0.0f, Unit::Percent, "Ampiezza stereo del segnale processato."),
            F ("offset", "Channel Offset", 0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Sfasamento del clock di campionamento e degli LFO tra canale sinistro e destro."),
            // ---------------------------------------------------------------- output
            F ("mix", "Mix", 0.0f, 100.0f, 100.0f, Scale::Linear, 0.0f, Unit::Percent, "Dry/Wet.", true, false),
            F ("output", "Output", -24.0f, 24.0f, 0.0f, Scale::Linear, 0.0f, Unit::Db, "Volume di uscita.", true, false),
            B ("autogain", "Auto Gain", false, "Compensazione automatica del guadagno (wet allineato al dry).", true, false),
            B ("guard", "Clip Guard", true, "Protezione dai picchi: soft-clip trasparente sotto -1 dBFS.", false, false),
            C ("os", "Oversampling", kOS, 1, "Oversampling di drive e quantizzatore (anti-aliasing).", false, false),
            // ---------------------------------------------------------------- LFO 1
            F ("l1rate", "LFO1 Rate", 0.01f, 40.0f, 1.0f, Scale::Log, 0.0f, Unit::Hz, "Velocita' LFO 1 (Free Mode)."),
            B ("l1sync", "LFO1 Sync", false, "Sincronizza LFO 1 al BPM del progetto."),
            divChoice ("l1div", "LFO1 Division", 9, "Divisione ritmica di LFO 1 in Sync."),
            C ("l1wave", "LFO1 Wave", kWaves, 0, "Forma d'onda LFO 1."),
            F ("l1depth", "LFO1 Depth", 0.0f, 100.0f, 100.0f, Scale::Linear, 0.0f, Unit::Percent, "Profondita' globale di LFO 1."),
            // ---------------------------------------------------------------- LFO 2
            F ("l2rate", "LFO2 Rate", 0.01f, 40.0f, 0.25f, Scale::Log, 0.0f, Unit::Hz, "Velocita' LFO 2 (Free Mode)."),
            B ("l2sync", "LFO2 Sync", false, "Sincronizza LFO 2 al BPM del progetto."),
            divChoice ("l2div", "LFO2 Division", 12, "Divisione ritmica di LFO 2 in Sync."),
            C ("l2wave", "LFO2 Wave", kWaves, 4, "Forma d'onda LFO 2."),
            F ("l2depth", "LFO2 Depth", 0.0f, 100.0f, 100.0f, Scale::Linear, 0.0f, Unit::Percent, "Profondita' globale di LFO 2."),
            // ---------------------------------------------------------------- matrix
            F ("m1bits",   "LFO1 > Bits",      -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO1 sulla profondita' in bit (+-12 bit)."),
            F ("m1rate",   "LFO1 > Rate",      -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO1 sul sample rate (+-5 ottave)."),
            F ("m1pre",    "LFO1 > Pre Cut",   -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO1 sul cutoff del pre-filtro (+-5 ottave)."),
            F ("m1post",   "LFO1 > Post Cut",  -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO1 sul cutoff del post-filtro (+-5 ottave)."),
            F ("m1drive",  "LFO1 > Drive",     -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO1 sul drive (+-24 dB)."),
            F ("m1jitter", "LFO1 > Jitter",    -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO1 sul jitter."),
            F ("m2bits",   "LFO2 > Bits",      -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO2 sulla profondita' in bit (+-12 bit)."),
            F ("m2rate",   "LFO2 > Rate",      -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO2 sul sample rate (+-5 ottave)."),
            F ("m2pre",    "LFO2 > Pre Cut",   -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO2 sul cutoff del pre-filtro (+-5 ottave)."),
            F ("m2post",   "LFO2 > Post Cut",  -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO2 sul cutoff del post-filtro (+-5 ottave)."),
            F ("m2drive",  "LFO2 > Drive",     -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO2 sul drive (+-24 dB)."),
            F ("m2jitter", "LFO2 > Jitter",    -100.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Bipolar, "Quantita' di modulazione LFO2 sul jitter."),
            // ---------------------------------------------------------------- glitch
            F ("grandom",  "Random Glitch",  0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Eventi casuali: reverse, tape-stop, gate e salti improvvisi di bit/sample rate."),
            F ("gstutter", "Digital Stutter", 0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent, "Probabilita' di stutter/retrigger sulla griglia."),
            F ("ghold",    "Sample Hold",     0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent, "Blocchi da 'crash di console': micro-loop di pochi millisecondi."),
            F ("gflip",    "Bit Flip",        0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent, "Inversione casuale dei bit nel codice quantizzato."),
            F ("gpitch",   "Pitch Artifacts", 0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent, "Artefatti di pitch casuali (varispeed, ottave, reverse)."),
            F ("gcorrupt", "Data Corruption", 0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Corruzione dei dati: byte-swap, XOR, bit bloccati, packet loss, pacchetti mescolati."),
            F ("gnoise",   "Digital Noise",   0.0f, 100.0f, 0.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Rumore LFSR stile console 8-bit, che segue l'inviluppo del segnale."),
            B ("gsync", "Glitch Sync", true, "Griglia degli eventi glitch sincronizzata al BPM."),
            divChoice ("gdiv", "Glitch Grid", 3, "Divisione ritmica della griglia glitch."),
            F ("gtime", "Glitch Time", 10.0f, 1000.0f, 125.0f, Scale::Log, 0.0f, Unit::Ms, "Durata della griglia glitch in modalita' libera."),
            F ("randamt", "Randomization", 0.0f, 100.0f, 50.0f, Scale::Linear, 0.0f, Unit::Percent,
               "Quanto il pulsante RANDOMIZE si allontana dalle impostazioni attuali.", false, false),
            B ("freeze", "Freeze", false, "Congela una porzione del segnale processato e la ripete in loop.", false, false),
            F ("frzlen", "Freeze Length", 20.0f, 2000.0f, 250.0f, Scale::Log, 0.0f, Unit::Ms, "Lunghezza del loop di Freeze."),
        }};
        return t;
    }

    float skewFactor (const ParamSpec& s)
    {
        const double prop = (s.centre - s.minValue) / (double) (s.maxValue - s.minValue);
        return (float) (std::log (0.5) / std::log (prop));
    }

    std::string fmt (const char* f, double v)
    {
        char buf[64];
        std::snprintf (buf, sizeof (buf), f, v);
        return buf;
    }
} // namespace

const ParamSpec& spec (int index) noexcept { return table()[(size_t) std::clamp (index, 0, kNumParams - 1)]; }

int indexOf (const std::string& id) noexcept
{
    for (int i = 0; i < kNumParams; ++i)
        if (id == table()[(size_t) i].id)
            return i;
    return -1;
}

float toNormalised (int index, float v) noexcept
{
    const auto& s = spec (index);
    v = std::clamp (v, s.minValue, s.maxValue);
    switch (s.scale)
    {
        case Scale::Log:  return (float) (std::log (v / s.minValue) / std::log (s.maxValue / s.minValue));
        case Scale::Skew: return std::pow ((v - s.minValue) / (s.maxValue - s.minValue), skewFactor (s));
        case Scale::Linear:
        default:          return (v - s.minValue) / (s.maxValue - s.minValue);
    }
}

float fromNormalised (int index, float n) noexcept
{
    const auto& s = spec (index);
    n = std::clamp (n, 0.0f, 1.0f);
    float v;
    switch (s.scale)
    {
        case Scale::Log:  v = (float) (s.minValue * std::pow ((double) s.maxValue / s.minValue, (double) n)); break;
        case Scale::Skew: v = s.minValue + (s.maxValue - s.minValue) * (n > 0.0f ? std::exp (std::log (n) / skewFactor (s)) : 0.0f); break;
        case Scale::Linear:
        default:          v = s.minValue + (s.maxValue - s.minValue) * n; break;
    }
    return snapToLegal (index, v);
}

float snapToLegal (int index, float v) noexcept
{
    const auto& s = spec (index);
    v = std::clamp (v, s.minValue, s.maxValue);
    if (s.type != ParamType::Float)
        return std::round (v);

    // Snap to a very fine grid (5 significant digits for log parameters, ~1e-5 of the
    // range otherwise). This makes value -> normalised -> value round trips exact, so
    // the host/APVTS never sees phantom changes (which would break undo/redo).
    double q;
    if (s.scale == Scale::Log)
    {
        const double mag = std::pow (10.0, std::floor (std::log10 (std::max (1.0e-9, (double) std::abs (v)))) - 4.0);
        q = std::round ((double) v / mag) * mag;
    }
    else
    {
        // decimal grid anchored at zero: defaults like 0, 1, 32, 100 sit exactly on it
        const double step = std::pow (10.0, std::floor (std::log10 ((double) s.maxValue - (double) s.minValue)) - 5.0);
        q = std::round ((double) v / step) * step;
    }
    return (float) std::clamp (q, (double) s.minValue, (double) s.maxValue);
}

std::string formatValue (int index, float v, bool withUnit)
{
    const auto& s = spec (index);
    if (s.type == ParamType::Bool)
        return v >= 0.5f ? "ON" : "OFF";
    if (s.type == ParamType::Choice)
    {
        const int i = std::clamp ((int) std::lround (v), 0, s.numChoices - 1);
        return s.choices[i];
    }

    switch (s.unit)
    {
        case Unit::Percent: return fmt (std::abs (v) < 9.95f ? "%.1f" : "%.0f", v) + (withUnit ? " %" : "");
        case Unit::Bipolar: return (v > 0.05f ? "+" : "") + fmt ("%.0f", v) + (withUnit ? " %" : "");
        case Unit::Bits:    return fmt ("%.1f", v) + (withUnit ? " bit" : "");
        case Unit::Db:      return (v > 0.05f ? "+" : "") + fmt ("%.1f", v) + (withUnit ? " dB" : "");
        case Unit::Ms:      return v < 100.0f ? fmt ("%.1f", v) + (withUnit ? " ms" : "")
                                              : fmt ("%.0f", v) + (withUnit ? " ms" : "");
        case Unit::Hz:
            if (index == pRate && v >= 191000.0f) return "FULL";
            if (v >= 1000.0f) return fmt (v >= 10000.0f ? "%.1f" : "%.2f", v / 1000.0) + (withUnit ? " kHz" : "k");
            return fmt (v < 10.0f ? "%.2f" : (v < 100.0f ? "%.1f" : "%.0f"), v) + (withUnit ? " Hz" : "");
        case Unit::None:
        default:            return fmt ("%.2f", v);
    }
}

float parseValue (int index, const std::string& text) noexcept
{
    const auto& s = spec (index);
    std::string t;
    for (char c : text)
        t += (char) std::tolower ((unsigned char) c);

    if (s.type == ParamType::Bool)
        return (t.find ("on") != std::string::npos || t == "1" || t == "true") ? 1.0f : 0.0f;

    if (s.type == ParamType::Choice)
    {
        for (int i = 0; i < s.numChoices; ++i)
        {
            std::string c;
            for (const char* p = s.choices[i]; *p != 0; ++p)
                c += (char) std::tolower ((unsigned char) *p);
            if (c == t)
                return (float) i;
        }
        return snapToLegal (index, (float) std::atof (t.c_str()));
    }

    if (index == pRate && t.find ("full") != std::string::npos)
        return s.maxValue;

    double v = std::atof (t.c_str());
    if (s.unit == Unit::Hz && t.find ('k') != std::string::npos)
        v *= 1000.0;
    return snapToLegal (index, (float) v);
}

int numDivisions() noexcept { return kNumDivs; }
const char* divisionName (int i) noexcept { return kDivs[std::clamp (i, 0, kNumDivs - 1)].name; }
double divisionBeats (int i) noexcept { return kDivs[std::clamp (i, 0, kNumDivs - 1)].beats; }

int numSnapBits() noexcept { return (int) (sizeof (kSnapBits) / sizeof (kSnapBits[0])); }

float snapBits (float bits) noexcept
{
    float best = kSnapBits[0];
    float bestDist = 1.0e9f;
    for (float b : kSnapBits)
    {
        // distance measured in log domain so the snap feels even across the range
        const float d = std::abs (std::log2 (b) - std::log2 (std::max (1.0f, bits)));
        if (d < bestDist) { bestDist = d; best = b; }
    }
    return best;
}

} // namespace corrotti
