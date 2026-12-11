// SPDX-License-Identifier: MIT

// Unit tests of the Music class of the GAX Sound Engine. The tests in agblib check the engine's model and the
// conversion. These tests open agblib's synthetic cartridge through detection. No game ROM is needed.

#include <cstddef>
#include <memory>
#include <string>

#include "agblib/agb/rom.h"
#include "agblib/testing/gax_cart.h"
#include "seqlib/testing/check.h"

#include "driver_tests.h"
#include "music.h"
#include "rom.h"

namespace agbsf2::gax
{
namespace
{

namespace cart = agblib::testing::gax_cart;

// Opens `rom` with this engine alone.
std::unique_ptr<Music> OpenGax(const Rom& rom)
{
    Overrides only;
    only.driver = Driver::kGax;
    std::string error;

    return agbsf2::OpenMusic(rom, only, error);
}

// The class gives the engine's name, the cartridge's one song with its address, name and author, and a loop from the
// song's start. The trace's first frame gives the player's place: the first frame starts step 0 of place 0. Channel
// 0's record follows. The listing of songs isn't written for this engine.
void TestSongs()
{
    cart::Cart image;
    image.PutInstrument(1, cart::OneRowInstrument(1, 0xFF, true));
    image.PutSong(0, cart::PatternSong({{0, 0xB1, 1, 0xFF, 15}}));
    const Rom rom = image.ToRom();
    const std::unique_ptr<Music> music = OpenGax(rom);
    SEQLIB_REQUIRE(music != nullptr);

    const SongReport report = music->InspectSong(0, ConvertSettings());
    const TraceResult trace = TraceText(*music, 0, 2);

    SEQLIB_CHECK(music->Log().front() == "GAX Sound Engine");
    SEQLIB_CHECK_EQ(music->SongCount(), 1);
    SEQLIB_CHECK(report.ok && !report.silent && report.loop_start == 0);
    SEQLIB_CHECK_EQ(report.address, cart::Cart::SongAddress(0));
    SEQLIB_CHECK(report.title == "Test" && report.author == "Nobody");
    SEQLIB_CHECK(trace.traced && trace.warnings.empty());
    SEQLIB_CHECK(trace.text.starts_with("0 g 00000000"));
    SEQLIB_CHECK(trace.text.find("\n0 c0 ") != std::string::npos);
    CheckNoListing(*music, 0);
}

// The trace of a song of the build 2.11 plays it by that build's rules, also where detection reads no routines of the
// library's copy: the channel's volume skips the factors at full level and plays at 0x100, where the rules of the
// builds from 3.0 on would give 0xFB.
void TestEarlierBuildTrace()
{
    cart::Cart image(cart::kEarlierVersion);
    image.PutInstrument(1, cart::OneRowInstrument(1, 0xFF, true), agblib::gax::Layout::kHandlers);
    image.PutPitchTable();
    image.PutHandlerSong(0, cart::PatternSong({{0, 0xB1, 1, 0xFF, 15}}));
    const Rom rom = image.ToRom();
    const std::unique_ptr<Music> music = OpenGax(rom);
    SEQLIB_REQUIRE(music != nullptr);

    const TraceResult trace = TraceText(*music, 0, 1);

    const size_t channel = trace.text.find("\n0 c0 ");
    SEQLIB_REQUIRE(trace.traced && channel != std::string::npos);
    const std::string line = trace.text.substr(channel + 1, trace.text.find('\n', channel + 1) - channel - 1);
    SEQLIB_CHECK(line.ends_with("00010000"));
}

} // namespace

void RunTests()
{
    TestSongs();
    TestEarlierBuildTrace();
}

} // namespace agbsf2::gax
