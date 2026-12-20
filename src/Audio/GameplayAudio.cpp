#include "Audio/GameplayAudio.h"
#include "Audio/AudioCatalog.h"

#include <algorithm>

namespace chrono::audio {
    GameplayAudio::GameplayAudio(AudioManager &a) : out(a){
        for (const auto &d : catalog)
            registered +=
                out.add(d.id, Bus::Effects, d.file, std::string(d.id).find("_loop") != std::string::npos);
    }

    void GameplayAudio::reset(){
        out.stopEffects();
        cooldown.clear();
        stride.clear();
        machines.clear();
        connected = interrupted = scanning = suspended = false;
    }

    void GameplayAudio::play(const std::string &id, const std::string &source, Priority p, float wait){
        if (wait > 0 && cooldown[id] > 0)
            return;
        for (const auto &d : catalog)
            if (id == d.id){
                if (out.play(id, source, p, d.gain) && wait > 0)
                    cooldown[id] = wait;
                return;
            }
    }

    void GameplayAudio::dispatch(const std::vector<Event> &batch, Mode mode, bool focus, float dt,
                                 const std::string &ui){
        using P = Priority;
        const auto high = P::Critical;
        if (!focus){
            if (focused)
                out.stopEffects();
            focused = false;
            scanning = false;
            suspended = true;
            return;
        }
        const bool regained = !focused;
        focused = true;
        for (auto &c : cooldown)
            c.second -= dt;
        const bool hold = mode != Mode::Active;
        if (hold && !suspended){
            for (const auto &m : machines)
                out.silence(m.first);
            out.silence("scanner");
        }
        if (!hold && suspended)
            for (const auto &m : machines)
                play(m.second, m.first);
        suspended = hold;
        const bool saved =
            std::any_of(batch.begin(), batch.end(), [](auto &e){ return e.kind == Cue::Intel; });
        const bool opening =
            std::any_of(batch.begin(), batch.end(), [](auto &e){ return e.kind == Cue::Channel && e.active; });
        bool echoStep = false;
        for (const auto &e : batch){
            const auto &s = e.source;
            bool on = e.active;
            switch (e.kind){
                case Cue::Rewind:
                case Cue::AutoRewind:
                    reset();
                    play(e.kind == Cue::Rewind ? "rewind" : "auto_rewind", "clock", high);
                    break;
                case Cue::RewindDenied:
                    play("denied", "clock", high, .23f);
                    break;
                case Cue::Capacity:
                    play("capacity", "clock", high);
                    break;
                case Cue::Warning:
                    if (on)
                        play("warning", "clock", high);
                    break;
                case Cue::EchoCreated:
                case Cue::Replace:
                    break; // Rewind already provides the audible transition.
                case Cue::EchoHold:
                    if (on)
                        play("hold", s, P::Normal, .25f);
                    break;
                case Cue::Step:
                case Cue::EchoStep: {
                    bool echo = e.kind == Cue::EchoStep;
                    if (hold || (echo && echoStep))
                        break;
                    if (echo){
                        if (cooldown["echo"] > 0)
                            break;
                        echoStep = true;
                        cooldown["echo"] = .115f;
                    }
                    play((echo ? "echo_step" : "step") + std::to_string(stride[s]++ % 4), s, P::Footstep);
                    break;
                }
                case Cue::Door:
                    play(on ? "open" : "close", s, P::Normal, .06f);
                    break;
                case Cue::Safety:
                case Cue::Blocked:
                    if (on)
                        play("blocked", s, P::Normal, .22f);
                    break;
                case Cue::Laser:
                    play(on ? "laser_on" : "laser_off", s, P::Normal, .13f);
                    break;
                case Cue::Switch:
                    play(on ? "switch_on" : "switch_off", s, P::Normal, .05f);
                    break;
                case Cue::Plate:
                    play(on ? "down" : "up", s, P::Normal, .05f);
                    break;
                case Cue::Timed:
                    play(on ? "timed" : "switch_off", s);
                    break;
                case Cue::Power:
                    if (on)
                        play("restore", s);
                    break;
                case Cue::Relay:
                    play(on ? "relay" : "switch_off", s);
                    break;
                case Cue::Granted:
                    if (on)
                        play("accepted", s, P::Normal, .18f);
                    break;
                case Cue::Denied:
                    if (on)
                        play("denied", s, high, .19f);
                    break;
                case Cue::Cargo:
                case Cue::Barrier: {
                    const std::string key = "machine/" + s;
                    bool cargo = e.kind == Cue::Cargo;
                    if (on){
                        machines[key] = cargo ? "cargo_loop" : "motor_loop";
                        if (!hold)
                            play(machines[key], key);
                    } else{
                        out.silence(key);
                        if (machines.erase(key) && !hold)
                            play(cargo ? "cargo_stop" : "motor_stop", s);
                    }
                    break;
                }
                case Cue::Freeze:
                    if (mode == Mode::Paused)
                        break;
                    play(on ? "freeze" : "resume", "analysis", high);
                    break;
                case Cue::Scan:
                    scanning = on;
                    if (on){
                        play("scan", "scanner");
                        scanDelay = .29f;
                    } else{
                        out.silence("scanner");
                        if (!saved)
                            play("scan_cancel", "scanner", high);
                    }
                    break;
                case Cue::Intel:
                    play("saved", "record", high);
                    break;
                case Cue::Channel:
                    if (on){
                        play(interrupted ? "reconnect" : "connect", "radio", high);
                        interrupted = false;
                    } else if (connected){
                        interrupted = opening;
                        play(opening ? "interrupt" : "disconnect", "radio", high);
                    }
                    connected = on;
                    break;
                case Cue::Focus:
                    if (!regained && ui.empty())
                        play("focus", "menu", high, .078f);
                    break;
                case Cue::Page:
                    if (!regained && ui.empty() && mode != Mode::Dialogue)
                        play("page", "menu", high, .1f);
                    break;
                case Cue::Victory:
                case Cue::LaserFailure:
                case Cue::Timeout:
                    out.stopEffects();
                    machines.clear();
                    scanning = false;
                    play(e.kind == Cue::Victory        ? "extract"
                         : e.kind == Cue::LaserFailure ? "laser_fail"
                                                       : "timeout",
                         "outcome", high);
                    if (e.kind != Cue::Victory)
                        play("failure", "outcome", high);
                    break;
            }
        }
        if (scanning && !hold && scanDelay > 0 && (scanDelay -= dt) <= 0)
            play("scan_loop", "scanner");
        if (!regained && !ui.empty())
            play(ui, "menu", high, ui == "setting" ? .09f : .045f);
    }
}
