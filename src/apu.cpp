
#include "apu.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <stdio.h>
#include <unistd.h>

APU::APU(Status *status, MMU *mmu, bool headless) {
    this->status = status;
    this->mmu = mmu;
    // TODO: Remove the headless check and just initialise audio correctly
    if (!headless)
        init_audio();
}

void APU::init_audio() {
    SDL_InitSubSystem(SDL_INIT_AUDIO);
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, audio_freq};
    // No callback: the emulation thread pushes samples itself (see APU::step), so the sound
    // is always in step with the emulated CPU and there is no second thread touching emulator memory.
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!stream) {
        fprintf(stderr, "Couldn't open audio: %s\n", SDL_GetError());
        status->audioAvailable = false;
        return;
    }
    prime_audio();
    SDL_ResumeAudioDevice(SDL_GetAudioStreamDevice(stream));
}

void APU::frame_sequencer_action(FrameSequencer *sequencer) {
    sequencer->frame_timer++;
    if (sequencer->frame_timer == 8192) {
        sequencer->frame_timer = 0;
        sequencer->frame_sequence++;
        sequencer->frame_sequence %= 8;

        sequencer->trigger_length = sequencer->frame_sequence % 2 == 0;
        sequencer->trigger_envelope = sequencer->frame_sequence == 7;
        sequencer->trigger_sweep = sequencer->frame_sequence == 2 || sequencer->frame_sequence == 6;
    } else {
        sequencer->trigger_length = false;
        sequencer->trigger_envelope = false;
        sequencer->trigger_sweep = false;
    }
}

bool APU::timer_action(Frequency *frequency) {
    if (frequency->freq_timer <= 0) {
        uint16_t wavelen = ((frequency->nrx4.frequency_msb << 8) | frequency->nrx3.frequency_lsb);
        frequency->freq_timer = 4 * (2048 - wavelen);
        return true;
    } else
        frequency->freq_timer--;
    return false;
}

void APU::duty_action(Frequency *frequency) {
    frequency->duty++;
    frequency->duty %= 8;
}

bool APU::length_timer_action(Frequency *frequency, FrameSequencer *sequencer) {
    if (sequencer->trigger_length && frequency->nrx4.length_enable && sequencer->length_timer) {
        sequencer->length_timer--;
        if (sequencer->length_timer <= 0)
            return false;
    }
    return true;
}

void APU::envelope_action(Envelope *envelope, FrameSequencer *sequencer) {
    if (sequencer->trigger_envelope && envelope->enabled && envelope->nrx2.period) {
        envelope->timer--;
        if (envelope->timer <= 0) {
            envelope->timer = envelope->nrx2.period;
            int direction = envelope->nrx2.direction ? 1 : -1;
            int new_volume = envelope->volume + direction;
            if (new_volume >= 0 && new_volume <= 0x0F)
                envelope->volume = new_volume;
            else
                envelope->enabled = false;
        }
    }
}

// Sweep -> Timer -> Duty -> Length Counter -> Envelope -> Mixer
uint8_t APU::get_ch1_sample(bool load) {
    // Load all options from memory
    // mmu->read_byte(0xFF15, false)// NR20
    if (load) {
    ch1.nrx1.value = mmu->read_byte(0xFF11, false);            // NR11
    ch1.envelope.nrx2.value = mmu->read_byte(0xFF12, false);   // NR12
    ch1.frequency.nrx3.value = mmu->read_byte(0xFF13, false);  // NR13
    ch1.frequency.nrx4.value = mmu->read_byte(0xFF14, false);  // NR14

    if (ch1.frequency.nrx4.trigger)
        reset_ch1();
    }


    bool triggered_timer = timer_action(&ch1.frequency);
    if (triggered_timer)
        duty_action(&ch1.frequency);
    frame_sequencer_action(&ch1.sequencer);

    ch1.enabled &= length_timer_action(&ch1.frequency, &ch1.sequencer);

    if (ch1.sequencer.trigger_envelope)
        envelope_action(&ch1.envelope, &ch1.sequencer);

    uint8_t sample = duties[ch1.nrx1.duty][ch1.frequency.duty];
    return sample * ch1.envelope.volume * ch1.enabled;
}

// Timer -> Duty -> Length Counter -> Envelope -> Mixer
uint8_t APU::get_ch2_sample(bool load) {
    // Load all options from memory
    // mmu->read_byte(0xFF15, false)// NR20
    if (load) {
    ch2.nrx1.value = mmu->read_byte(0xFF16, false);            // NR21
    ch2.envelope.nrx2.value = mmu->read_byte(0xFF17, false);   // NR22
    ch2.frequency.nrx3.value = mmu->read_byte(0xFF18, false);  // NR23
    ch2.frequency.nrx4.value = mmu->read_byte(0xFF19, false);  // NR24

    if (ch2.frequency.nrx4.trigger)
        reset_ch2();
    }


    // Execute all the channel actions
    bool triggered_timer = timer_action(&ch2.frequency);
    if (triggered_timer)
        duty_action(&ch2.frequency);

    frame_sequencer_action(&ch2.sequencer);

    ch2.enabled &= length_timer_action(&ch2.frequency, &ch2.sequencer);

    if (ch2.sequencer.trigger_envelope)
        envelope_action(&ch2.envelope, &ch2.sequencer);

    // Create sample
    uint8_t sample = duties[ch2.nrx1.duty][ch2.frequency.duty];
    return sample * ch2.envelope.volume * ch2.enabled;
}

// Wave: Timer -> Wave -> Length Counter -> Volume -> Mixer
uint8_t APU::get_ch3_sample(bool load) {
    // Load all options from memory
    if (load) {
    wave.nr30.value = mmu->read_byte(0xFF1A, false);            // NR30
    wave.nr31.value = mmu->read_byte(0xFF1B, false);            // NR32
    wave.nr32.value = mmu->read_byte(0xFF1C, false);            // NR32
    wave.frequency.nrx3.value = mmu->read_byte(0xFF1D, false);  // NR33
    wave.frequency.nrx4.value = mmu->read_byte(0xFF1E, false);  // NR34

    // Reset channel state
    if (wave.frequency.nrx4.trigger)
        reset_ch3();
    }


    // Execute all the channel actions
    frame_sequencer_action(&wave.sequencer);

    // Timer action
    bool triggered_timer = timer_action(&wave.frequency);

    // Wave action
    if (triggered_timer)
        ++wave.sample %= 32;

    uint8_t sample = mmu->read_byte(0xff30 + (wave.sample / 2), false);
    if (wave.sample % 2)
        sample = sample & 0xf;
    else
        sample = sample >> 4;

    // Length Counter action
    wave.enabled &= length_timer_action(&wave.frequency, &wave.sequencer);

    // Volume action
    int shift_vol = wave.nr32.volume ? wave.nr32.volume - 1 : 4;
    sample >>= shift_vol;

    return sample * wave.enabled * wave.nr30.dac_power;
}

// Noise: Timer -> LFSR -> Length Counter -> Envelope -> Mixer
uint8_t APU::get_ch4_sample(bool load) {
    // Load all options from memory
    if (load) {
    noise.nrx1.value = mmu->read_byte(0xFF20, false);            // NR41
    noise.envelope.nrx2.value = mmu->read_byte(0xFF21, false);   // NR42
    noise.nr43.value = mmu->read_byte(0xFF22, false);            // NR43
    noise.frequency.nrx4.value = mmu->read_byte(0xFF23, false);  // NR44

    if (noise.frequency.nrx4.trigger)
        reset_ch4();
    }


    // Execute all the channel actions
    frame_sequencer_action(&noise.sequencer);

    // Timer and LFSR action
    noise.frequency.freq_timer--;
    if (noise.frequency.freq_timer <= 0) {
        noise.frequency.freq_timer = divisor[noise.nr43.divisor] << noise.nr43.clock_shift;
        uint8_t xor_res = (noise.lfsr & 0x1) ^ ((noise.lfsr & 0x2) >> 1);
        noise.lfsr = (noise.lfsr >> 1) | (xor_res << 14);

        if (noise.nr43.width_mode) {
            noise.lfsr &= ~(1 << 6);
            noise.lfsr |= (xor_res << 6);
        }
    }

    // Length Counter action
    noise.enabled &= length_timer_action(&noise.frequency, &noise.sequencer);

    // Envelope action
    envelope_action(&noise.envelope, &noise.sequencer);

    uint8_t sample = (~noise.lfsr & 0x1) * noise.envelope.volume;
    return sample * noise.enabled;
}

void APU::reset_ch1() {
    ch1.frequency.nrx4.trigger = 0;
    mmu->memory[0xFF14] = ch1.frequency.nrx4.value;

    ch1.envelope.volume = ch1.envelope.nrx2.init_vol;
    ch1.enabled = true;
    if (ch1.nrx1.length_load)
        ch1.sequencer.length_timer = 64 - ch1.nrx1.length_load;
    ch1.envelope.enabled = true;
    // ch1.envelope.timer = ch1.envelope.nrx2.period;
}

void APU::reset_ch2() {
    // Reset trigger
    ch2.frequency.nrx4.trigger = 0;
    mmu->memory[0xFF19] = ch2.frequency.nrx4.value;

    ch2.enabled = true;

    if (!ch2.sequencer.length_timer)
        ch2.sequencer.length_timer = 64 - ch2.nrx1.length_load;

    ch2.envelope.volume = ch2.envelope.nrx2.init_vol;
    ch2.envelope.enabled = true;
}

void APU::reset_ch3() {
    // Reset trigger
    wave.frequency.nrx4.trigger = 0;
    mmu->memory[0xFF1E] = wave.frequency.nrx4.value;

    wave.enabled = true;
    wave.sample = 0;
    if (!wave.sequencer.length_timer)
        wave.sequencer.length_timer = 256 - wave.nr31.length_load;
}

void APU::reset_ch4() {
    // Reset trigger
    noise.frequency.nrx4.trigger = 0;
    mmu->memory[0xFF23] = noise.frequency.nrx4.value;

    if (!noise.sequencer.length_timer)
        noise.sequencer.length_timer = 64 - noise.nrx1.length_load;

    noise.enabled = true;

    noise.lfsr = 0x7fff;
    noise.envelope.volume = noise.envelope.nrx2.init_vol;
    noise.envelope.enabled = true;
}

// Turns the summed channel outputs of one sample period into a final 16-bit sample.
int16_t APU::mix_sample(int sum1, int sum2, int sum3, int sum4, int ticks) {
    // Respect the game's mixer settings: NR51 chooses which channels are heard, NR50 is the master volume.
    // Games often leave a channel "running" but routed to nothing, and that must stay silent.
    uint8_t nr50 = mmu->read_byte(0xFF24, false);
    uint8_t nr51 = mmu->read_byte(0xFF25, false);
    if (!(nr51 & 0x11)) sum1 = 0;
    if (!(nr51 & 0x22)) sum2 = 0;
    if (!(nr51 & 0x44)) sum3 = 0;
    if (!(nr51 & 0x88)) sum4 = 0;
    float master = ((float)std::max((nr50 >> 4) & 7, nr50 & 7) + 1.0f) / 8.0f;

    // Each channel is 0..15, so the sum is 0..60. Remove the constant offset with a simple
    // high-pass filter so silence is really silent, then scale to a comfortable volume.
    float in = master * (float)(sum1 + sum2 + sum3 + sum4) / (float)ticks;
    float out = in - hp_prev_in + 0.999f * hp_prev_out;
    hp_prev_in = in;
    hp_prev_out = out;

    // Fade in/out over ~50 ms when sound is toggled, to avoid clicks
    float target = (status->isPaused || !status->soundEnabled) ? 0.0f : 1.0f;
    const float step = 1.0f / 2205.0f;
    if (gain < target)
        gain = std::min(gain + step, target);
    else if (gain > target)
        gain = std::max(gain - step, target);

    float sample = out * 200.0f * gain;
    sample = std::max(-32768.0f, std::min(32767.0f, sample));
    return (int16_t)sample;
}

// Used by tests: runs one output sample worth of ticks and returns the mixed sample.
int16_t APU::get_next_sample() {
    int ticks = sample_rate + 1;
    int sum1 = 0, sum2 = 0, sum3 = 0, sum4 = 0;
    for (int i = 0; i < ticks; i++) {
        bool load = (i == 0);
        sum1 += get_ch1_sample(load);
        sum2 += get_ch2_sample(load);
        sum3 += get_ch3_sample(load);
        sum4 += get_ch4_sample(load);
    }
    return mix_sample(sum1, sum2, sum3, sum4, ticks);
}

// Silence queued at the start (and after an underrun) so the sound device never runs dry between
// frames. This is the sound's latency: about 55 ms.
void APU::prime_audio() {
    if (!stream)
        return;
    std::vector<int16_t> silence(2 * 2400, 0);
    SDL_PutAudioStreamData(stream, silence.data(), (int)(silence.size() * sizeof(int16_t)));
}

void APU::flush_audio() {
    if (!stream || out_count == 0)
        return;
    const int frame_bytes = 2 * (int)sizeof(int16_t);
    int queued = SDL_GetAudioStreamQueued(stream);

    // The emulator is paced by the PC's clock and the sound device has its own, which differ by a
    // tiny amount. Nudge the sample rate to keep the queue near its target so it never runs dry
    // (crackle) or piles up (lag). The queue level is only a rough reading, because the device takes
    // its data in chunks of about 1000 samples, so the correction is small and gentle (at most 0.2%).
    // A stronger one would be heard as a wobble in the pitch.
    double error = (double)(queued / frame_bytes) - 2400.0;
    double factor = 1.0 + std::max(-0.002, std::min(0.002, error / 1000000.0));
    cycles_per_sample = (4194304.0 / 44100.0) * factor;

    if (queued < 256 * frame_bytes) {
        prime_audio();  // ran dry: refill the cushion
        if (++underruns <= 5)
            fprintf(stderr, "[audio] sound queue ran dry (%d), refilling\n", underruns);
    }
    if (queued > 8000 * frame_bytes) {
        out_count = 0;  // emulator running ahead of the sound device: drop this chunk
        return;
    }
    SDL_PutAudioStreamData(stream, out_buf, out_count * frame_bytes);
    out_count = 0;
}

// Called by the emulator after every CPU step with the number of T-cycles that just ran.
void APU::step(int cycles) {
    if (!stream)
        return;
    for (int i = 0; i < cycles; i++) {
        bool load = (ticks_in_sample == 0);
        sum_ch1 += get_ch1_sample(load);
        sum_ch2 += get_ch2_sample(load);
        sum_ch3 += get_ch3_sample(load);
        sum_ch4 += get_ch4_sample(load);
        ticks_in_sample++;

        sample_acc += 1.0;
        if (sample_acc >= cycles_per_sample) {
            sample_acc -= cycles_per_sample;
            int16_t s = mix_sample(sum_ch1, sum_ch2, sum_ch3, sum_ch4, ticks_in_sample);
            sum_ch1 = sum_ch2 = sum_ch3 = sum_ch4 = 0;
            ticks_in_sample = 0;
            out_buf[out_count * 2] = s;
            out_buf[out_count * 2 + 1] = s;
            if (++out_count >= 256)
                flush_audio();
        }
    }
}
