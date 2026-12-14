// Offline check of Bass: the SFZ reader on a made-up library, then every installed library and preset played through the processor
// (finite, level, which presets are silent), and with --download <id> a real download into a temporary folder. Writes one riff per
// library to <out dir>. Prints ALL OK.
//   BassCheck [out dir] [--download id]
#include "SamplerCheck.h"

using namespace db;

namespace
{
// A delta-blues bass line in E
const std::vector<Note> riff = { { 0.0, 0.4, 28, 100 }, { 0.5, 0.4, 28, 90 }, { 1.0, 0.4, 31, 95 }, { 1.5, 0.4, 33, 100 },
                                 { 2.0, 0.4, 35, 100 }, { 2.5, 0.4, 33, 90 }, { 3.0, 0.8, 28, 110 } };
}

int main (int argc, char** argv)
{
    return runCheck (argc, argv, riff, "tools\\fetch-libraries.ps1");
}
