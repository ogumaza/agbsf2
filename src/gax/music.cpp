// SPDX-License-Identifier: MIT

// The GAX Sound Engine behind the Music interface.

#include "music.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "xsflib/bytes.h"

#include "gax/convert.h"
#include "gax/driver.h"
#include "gax/player.h"
#include "gax/soundfont.h"
#include "module_music.h"
#include "rom.h"

namespace agbsf2::gax
{
namespace
{

using xsflib::AppendLe16;
using xsflib::AppendLe32;

// The model as the trace reads it: its channels by number.
struct TracedPlayer
{
    const Channel& ChannelAt(int c) const
    {
        return player.Channels()[size_t(c)];
    }

    uint32_t Unmodelled() const
    {
        return player.Unmodelled();
    }

    Player& player;
};

// Returns a channel's record in the order of the driver's fields, then the mixer's step and volume of the last frame.
std::vector<uint8_t> ChannelBytes(const Channel& c)
{
    std::vector<uint8_t> bytes;
    for (const uint32_t byte :
         {uint32_t(c.empty_pattern), uint32_t(c.rest), uint32_t(c.wave_slot), uint32_t(uint8_t(c.direction)),
          uint32_t(c.window_on), uint32_t(uint8_t(c.window_direction)), uint32_t(c.window_timer),
          uint32_t(c.vibrato_wait), uint32_t(c.envelope_level), uint32_t(c.perf_volume), uint32_t(c.volume)})
    {
        bytes.push_back(uint8_t(byte));
    }
    AppendLe16(bytes, uint16_t(c.perf_pitch));
    AppendLe16(bytes, uint16_t(c.vibrato));
    for (const uint32_t byte : {uint32_t(c.perf_speed), uint32_t(c.fixed), uint32_t(c.step_volume),
                                uint32_t(c.perf_timer), uint32_t(c.jump_count), uint32_t(c.released)})
    {
        bytes.push_back(uint8_t(byte));
    }
    for (const int32_t half :
         {int32_t(c.volume_slide), int32_t(c.pitch_slide), int32_t(c.perf_volume_slide), int32_t(c.perf_pitch_slide),
          int32_t(c.slide_target), int32_t(c.slide_step), int32_t(c.delay), int32_t(c.perf_row),
          int32_t(c.envelope_frame), int32_t(c.vibrato_place)})
    {
        AppendLe16(bytes, uint16_t(half));
    }
    for (const uint32_t word : {c.instrument, c.next_step, c.table, uint32_t(c.position), uint32_t(c.window_place)})
    {
        AppendLe32(bytes, word);
    }
    AppendLe16(bytes, uint16_t(c.pitch));
    bytes.push_back(c.delayed_note);
    bytes.push_back(c.delayed_instrument);
    AppendLe32(bytes, c.step);
    AppendLe32(bytes, c.mix_volume);

    return bytes;
}

// Returns the player's variables in the order of the driver's fields: the place in the pattern tables, the step, the
// speed, whether the song plays, the frames to the next step, and whether the frame starts a step and a pattern.
std::vector<uint8_t> PlaceBytes(const TracedPlayer& traced)
{
    const Sequencer& s = traced.player.State();
    std::vector<uint8_t> bytes;
    AppendLe16(bytes, uint16_t(s.place));
    AppendLe16(bytes, uint16_t(s.step));
    AppendLe16(bytes, s.speed);
    for (const uint32_t byte :
         {uint32_t(s.active), uint32_t(uint8_t(s.tick)), uint32_t(s.step_now), uint32_t(s.new_pattern)})
    {
        bytes.push_back(uint8_t(byte));
    }

    return bytes;
}

class GaxMusic : public SongListMusic<DriverInfo, InstrumentSet>
{
public:
    // Keeps a reference to `rom`. The ROM has to outlive this.
    GaxMusic(const Rom& rom, DriverInfo info)
        : SongListMusic("GAX Sound Engine", rom, std::move(info), gax::InspectSong, gax::ConvertSong)
    {
    }

    // Writes the model's state after each frame: the player's variables, then each of the song's channels.
    bool Trace(int song, long long frames, std::FILE* out, std::vector<std::string>& warnings) const override
    {
        if (song < 0 || song >= SongCount())
        {
            return false;
        }

        const DriverInfo& info = Detected();
        const agblib::gax::Song& entry = info.songs[size_t(song)];
        Player player(GameRom(), entry, info.SettingsOf(entry.address), &info.PlayerBuild());
        TracedPlayer traced{player};
        const auto frame = [&]()
        {
            player.Frame();
            return true;
        };
        const auto channels = [](const TracedPlayer& p)
        {
            return p.player.Channels().size();
        };
        TraceModel(traced, "player", frame, channels, PlaceBytes, ChannelBytes, frames, out, warnings);

        return true;
    }
};

} // namespace

std::unique_ptr<Music> MakeMusic(const Rom& rom, DriverInfo info)
{
    return std::make_unique<GaxMusic>(rom, std::move(info));
}

std::unique_ptr<Music> OpenMusic(const Rom& rom, const Overrides&, std::string& error)
{
    return OpenDetected(rom, DetectDriver, MakeMusic, error);
}

} // namespace agbsf2::gax
