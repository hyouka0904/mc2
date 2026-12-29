#include <cmath>
// SPDX-License-Identifier: GPL-3.0-only
// Tests for GameOS command line options, the PNG writer and the fixed-step
// clock used by the deterministic screenshot tests.

#include "mc2test.h"

#include "platform_clock.h"
#include "utils/png_writer.h"
#include "utils/run_options.h"

#include <cstring>
#include <vector>
#include <zlib.h>

using gos_run_options::Options;

static bool parseArgs(std::vector<const char*> args, Options& o, std::string* err = nullptr)
{
    args.insert(args.begin(), "mc2");
    return gos_run_options::parse((int)args.size(), args.data(), o, err);
}

TEST(run_options_defaults_are_real_time)
{
    Options o;
    CHECK(parseArgs({"-mission", "mc2_01"}, o));
    CHECK_EQ(o.fixed_step_us, 0u);
    CHECK(!o.has_seed);
    CHECK(o.capture_frames.empty());
    CHECK_EQ(o.exit_after_frame, 0u);
}

TEST(run_options_parses_deterministic_flags)
{
    Options o;
    CHECK(parseArgs({"-fixedstep", "33", "-seed", "42", "-capture-frames", "600,300,300,900",
                     "-capture-dir", "/tmp/x", "-mission", "mc2_01"}, o));
    CHECK_EQ(o.fixed_step_us, 33000u);
    CHECK(o.has_seed);
    CHECK_EQ(o.seed, 42u);
    REQUIRE(o.capture_frames.size() == 3); // sorted, duplicates removed
    CHECK_EQ(o.capture_frames[0], 300u);
    CHECK_EQ(o.capture_frames[2], 900u);
    CHECK(o.should_capture(600));
    CHECK(!o.should_capture(601));
    CHECK_EQ(o.capture_in(590, 650), 600u);
    CHECK_EQ(o.capture_in(599, 600), 600u);
    CHECK_EQ(o.capture_in(600, 650), 0u);
    CHECK(o.capture_dir == "/tmp/x");
    CHECK_EQ(o.exit_after_frame, 900u); // defaults to the last capture
}

TEST(run_options_explicit_exit_wins)
{
    Options o;
    CHECK(parseArgs({"-capture-frames", "10", "-exit-after", "5"}, o));
    CHECK_EQ(o.exit_after_frame, 5u);
}

TEST(run_options_rejects_bad_values)
{
    const char* bad[][2] = {
        {"-fixedstep", "0"}, {"-fixedstep", "abc"}, {"-fixedstep", "5000"},
        {"-seed", "-1"}, {"-capture-frames", "1,,2"}, {"-capture-frames", "0"},
        {"-capture-frames", "12x"}, {"-exit-after", "0"},
    };
    for (auto& b : bad) {
        Options o;
        std::string err;
        CHECK(!parseArgs({b[0], b[1]}, o, &err));
        CHECK(err.find(b[0]) == 0);
    }
    Options o;
    CHECK(!parseArgs({"-seed"}, o)); // missing value
}

TEST(run_options_datapath)
{
    Options o;
    CHECK(parseArgs({"-datapath", "/games/mc2", "-mission", "mc2_01"}, o));
    CHECK(o.data_path == "/games/mc2");
    Options none;
    CHECK(parseArgs({"-mission", "mc2_01"}, none));
    CHECK(none.data_path.empty());
    Options bad;
    CHECK(!parseArgs({"-datapath"}, bad));
}

TEST(run_options_version)
{
    Options o;
    CHECK(parseArgs({"-version"}, o));
    CHECK(o.print_version);
    Options o2;
    CHECK(parseArgs({"--version"}, o2));
    CHECK(o2.print_version);
    Options none;
    CHECK(parseArgs({"-mission", "mc2_01"}, none));
    CHECK(!none.print_version);
}

TEST(capture_file_name_is_zero_padded)
{
    CHECK(gos_run_options::capture_file_name(300) == "capture_000300.png");
}

static uint32_t be32(const uint8_t* p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

TEST(png_writer_produces_valid_png)
{
    const int w = 3, h = 2;
    // bottom-up RGBA: row 0 in memory is the bottom row of the image
    const uint8_t rgba[] = {
        1, 2, 3, 255,   4, 5, 6, 255,   7, 8, 9, 255,
        10, 11, 12, 0,  13, 14, 15, 0,  16, 17, 18, 0,
    };
    std::vector<uint8_t> png;
    REQUIRE(png_writer::encode_rgb(rgba, w, h, w * 4, true, png));
    REQUIRE(png.size() > 8 + 25 + 12 + 12);
    CHECK(memcmp(png.data(), "\x89PNG\r\n\x1a\n", 8) == 0);

    // walk chunks, verify CRCs and collect IDAT
    size_t pos = 8;
    std::vector<uint8_t> idat;
    int chunks = 0;
    while (pos + 12 <= png.size()) {
        const uint32_t len = be32(&png[pos]);
        const uint8_t* type = &png[pos + 4];
        REQUIRE(pos + 12 + len <= png.size());
        uLong crc = crc32(crc32(0L, Z_NULL, 0), type, 4 + len);
        CHECK_EQ((uint32_t)crc, be32(&png[pos + 8 + len]));
        if (!memcmp(type, "IHDR", 4)) {
            CHECK_EQ(be32(type + 4), (uint32_t)w);
            CHECK_EQ(be32(type + 8), (uint32_t)h);
            CHECK_EQ((int)type[12], 8);
            CHECK_EQ((int)type[13], 2);
        }
        if (!memcmp(type, "IDAT", 4))
            idat.insert(idat.end(), type + 4, type + 4 + len);
        pos += 12 + len;
        ++chunks;
    }
    CHECK_EQ(chunks, 3);
    CHECK_EQ(pos, png.size());

    std::vector<uint8_t> raw((w * 3 + 1) * h);
    uLongf rawLen = raw.size();
    REQUIRE(uncompress(raw.data(), &rawLen, idat.data(), idat.size()) == Z_OK);
    CHECK_EQ((size_t)rawLen, raw.size());
    // first image row = last memory row (flipped), filter byte 0, alpha dropped
    const uint8_t expect[] = {0, 10, 11, 12, 13, 14, 15, 16, 17, 18,
                              0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    CHECK(memcmp(raw.data(), expect, sizeof(expect)) == 0);
}

TEST(png_writer_rejects_bad_input)
{
    std::vector<uint8_t> png;
    uint8_t px[4] = {};
    CHECK(!png_writer::encode_rgb(nullptr, 1, 1, 4, false, png));
    CHECK(!png_writer::encode_rgb(px, 0, 1, 4, false, png));
    CHECK(!png_writer::encode_rgb(px, 2, 1, 4, false, png)); // stride too small
}

TEST(fixed_step_clock_only_moves_on_advance)
{
    platform_clock::set_fixed_step(33000);
    CHECK(platform_clock::is_fixed());
    const uint64_t t0 = platform_clock::now_ns();
    CHECK_EQ(platform_clock::now_ns(), t0);
    platform_clock::advance_frame();
    platform_clock::advance_frame();
    CHECK_EQ(platform_clock::now_ns() - t0, (uint64_t)66000000);
    CHECK(t0 > 0); // 0 means "never" to game code

    platform_clock::set_fixed_step(0);
    CHECK(!platform_clock::is_fixed());
    const uint64_t r0 = platform_clock::now_ns();
    platform_clock::advance_frame(); // no-op in real time
    CHECK(platform_clock::now_ns() >= r0);
}

// ---------------------------------------------------------------- input script
#include "utils/input_script.h"

using input_script::Event;
using input_script::Type;

TEST(input_script_parses_all_actions)
{
    std::vector<Event> ev;
    std::string err;
    REQUIRE(input_script::parse(
        "# comment line\n"
        "\n"
        "20 key Escape   # trailing comment\n"
        "10 move 512 384\n"
        "11 click left\n"
        "30 keydown Left Shift\n"
        "31 up right\n",
        ev, &err));
    REQUIRE(ev.size() == 7);
    // sorted by frame, click and key expand to down + up two frames later
    CHECK_EQ(ev[0].frame, 10u);
    CHECK(ev[0].type == Type::Move);
    CHECK_EQ(ev[0].x, 512);
    CHECK_EQ(ev[0].y, 384);
    CHECK(ev[1].type == Type::ButtonDown && ev[1].frame == 11 && ev[1].button == 0);
    CHECK(ev[2].type == Type::ButtonUp && ev[2].frame == 13);
    CHECK(ev[3].type == Type::KeyDown && ev[3].key == "Escape" && ev[3].frame == 20);
    CHECK(ev[4].type == Type::KeyUp && ev[4].frame == 22);
    CHECK(ev[5].key == "Left Shift");
    CHECK(ev[6].type == Type::ButtonUp && ev[6].button == 2);
}

TEST(input_script_parses_text)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("40 text \xe6\xb8\xac\xe8\xa9\xa6 two  words\n", ev, nullptr));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].type == Type::Text && ev[0].frame == 40);
    CHECK(ev[0].key == "\xe6\xb8\xac\xe8\xa9\xa6 two words"); // single spaces, as for key names
    CHECK(!input_script::parse("40 text\n", ev, nullptr));
}

TEST(input_script_reports_line_numbers)
{
    const char* bad[] = {"5 move 1\n", "x move 1 2\n", "0 move 1 2\n", "5 click elbow\n",
                         "5 jump\n", "5\n", "5 key\n", "5 move -1 2\n"};
    for (const char* text : bad) {
        std::vector<Event> ev;
        std::string err;
        CHECK(!input_script::parse(std::string("1 move 0 0\n") + text, ev, &err));
        CHECK(err.find("line 2:") == 0);
    }
}

TEST(input_script_player_hands_out_due_events_once)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("5 move 1 1\n5 down left\n9 up left\n", ev, nullptr));
    input_script::Player p(ev);
    CHECK(p.take(4).empty());
    CHECK_EQ(p.take(5).size(), (size_t)2);
    CHECK(p.take(5).empty());
    CHECK_EQ(p.take(20).size(), (size_t)1); // late frames still deliver
    CHECK(p.finished());
}

static bool g_ready = false;
static bool test_ready(Event& e)
{
    if (e.type == Type::PointAtButton) {
        e.x = 100;
        e.y = 50;
    }
    return g_ready;
}

TEST(input_script_parses_wait_and_button)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("10 wait [room] mode 2\n20 button 101\n", ev, nullptr));
    REQUIRE(ev.size() == (size_t)4);
    CHECK(ev[0].type == Type::Wait);
    CHECK(ev[0].key == "[room] mode 2");
    CHECK(ev[1].type == Type::PointAtButton);
    CHECK_EQ(ev[1].button, 101);
    CHECK(ev[2].type == Type::ButtonDown && ev[2].frame == 30u);
    CHECK(ev[3].type == Type::ButtonUp && ev[3].frame == 32u);
    CHECK(!input_script::parse("10 wait\n", ev, nullptr));
    CHECK(!input_script::parse("10 button x\n", ev, nullptr));
    REQUIRE(input_script::parse("10 point unit 3\n20 point enemy\n", ev, nullptr));
    REQUIRE(ev.size() == (size_t)2);   // no click
    CHECK(ev[0].type == Type::PointAtButton && ev[0].button == 2000003);
    CHECK(ev[1].type == Type::PointAtButton && ev[1].button == 2010000);
    CHECK(!input_script::parse("10 point 3\n", ev, nullptr));
    CHECK(!input_script::parse("10 point unit\n", ev, nullptr));
}

TEST(input_script_numbers_the_waits_in_frame_order)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("30 wait c\n10 wait a\n20 key A\n25 wait b\n", ev, nullptr));
    REQUIRE(ev.size() == (size_t)5);   // the key is a press and a release
    CHECK(ev[0].key == "a" && ev[0].button == 0);
    CHECK(ev[3].key == "b" && ev[3].button == 1);
    CHECK(ev[4].key == "c" && ev[4].button == 2);
}

TEST(input_script_parses_quit)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("10 wait done\n20 quit\n", ev, nullptr));
    REQUIRE(ev.size() == (size_t)2);
    CHECK(ev[1].type == Type::Quit && ev[1].frame == 20u);
    CHECK(!input_script::parse("10 quit now\n", ev, nullptr));
}

TEST(input_script_holds_move_later_events_back)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("10 wait ready\n12 key A\n", ev, nullptr));
    input_script::Player p(ev);
    CHECK(p.hasHolds());
    size_t index = 99;
    REQUIRE(p.nextWait(&index) != nullptr);
    CHECK_EQ(index, (size_t)0);
    g_ready = false;
    CHECK(p.take(10, test_ready).empty());
    CHECK(p.take(11, test_ready).empty());
    CHECK(p.take(12, test_ready).empty());   // still held, the key with it
    CHECK_EQ(p.delay(), 3u);
    g_ready = true;
    CHECK_EQ(p.take(13, test_ready).size(), (size_t)1);   // the wait
    CHECK_EQ(p.delay(), 3u);
    CHECK(p.nextWait(&index) == nullptr);
    CHECK(p.take(14, test_ready).empty());
    CHECK_EQ(p.take(15, test_ready).size(), (size_t)1);   // the key, 2 frames after the wait
}

TEST(input_script_optional_button_gives_up)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("5 button? 7\n30 key A\n", ev, nullptr));
    REQUIRE(ev.size() == (size_t)5);
    CHECK(ev[0].optional != 0 && ev[1].optional == ev[0].optional && ev[2].optional == ev[0].optional);
    input_script::Player p(ev);
    g_ready = false;
    for (uint32_t f = 5; f < 5 + input_script::kOptionalButtonFrames; ++f)
        CHECK(p.take(f, test_ready).empty());		// held for a while
    // then the click is dropped, and the key comes as late as the hold was long
    CHECK(p.take(5 + input_script::kOptionalButtonFrames, test_ready).empty());
    const uint32_t keyAt = 30 + input_script::kOptionalButtonFrames;
    CHECK(p.take(keyAt - 1, test_ready).empty());
    const std::vector<Event> due = p.take(keyAt, test_ready);
    REQUIRE(due.size() == (size_t)1);
    CHECK(due[0].type == Type::KeyDown);
}

TEST(input_script_button_fills_in_its_position)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("5 button 7\n", ev, nullptr));
    input_script::Player p(ev);
    g_ready = true;
    const std::vector<Event> due = p.take(5, test_ready);
    REQUIRE(due.size() == (size_t)1);
    CHECK_EQ(due[0].x, 100);
    CHECK_EQ(due[0].y, 50);
    CHECK(p.take(14, test_ready).empty());
    CHECK_EQ(p.take(15, test_ready).size(), (size_t)1);
}

TEST(run_options_windowed_flag)
{
    Options o;
    CHECK(!o.windowed);
    CHECK(parseArgs({"-windowed", "-mission", "x"}, o));
    CHECK(o.windowed);
}

TEST(run_options_no_update_check_flag)
{
    Options o;
    CHECK(!o.no_update_check);
    CHECK(parseArgs({"-noupdatecheck"}, o));
    CHECK(o.no_update_check);
}

TEST(run_options_draw_captures_only_flag)
{
    Options o;
    CHECK(!o.draw_captures_only);
    CHECK(parseArgs({"-draw-captures-only", "-capture-frames", "5,9"}, o));
    CHECK(o.draw_captures_only);
    CHECK(o.should_capture(9) && !o.should_capture(8));
}

TEST(run_options_frame_pace)
{
    Options o;
    CHECK(o.frame_pace_us == 0);
    CHECK(parseArgs({"-frame-pace", "3"}, o));
    CHECK(o.frame_pace_us == 3000);
    Options bad;
    CHECK(!parseArgs({"-frame-pace", "0"}, bad));
}

TEST(run_options_logic_steps)
{
    Options o;
    CHECK(o.logic_steps == 1);
    CHECK(parseArgs({"-logic-steps", "3"}, o));
    CHECK(o.logic_steps == 3);
    Options bad;
    CHECK(!parseArgs({"-logic-steps", "0"}, bad));
    CHECK(!parseArgs({"-logic-steps", "9"}, bad));
}

TEST(run_options_bot_port)
{
    Options o;
    CHECK(o.bot_port == 0);
    CHECK(parseArgs({"-bot-port", "27100"}, o));
    CHECK(o.bot_port == 27100);
    Options bad;
    CHECK(!parseArgs({"-bot-port", "0"}, bad));
    CHECK(!parseArgs({"-bot-port", "70000"}, bad));
    CHECK(!parseArgs({"-bot-port"}, bad));
}

TEST(run_options_shader_reload_flag)
{
    Options o;
    CHECK(!o.shader_reload);
    CHECK(parseArgs({"-shader-reload"}, o));
    CHECK(o.shader_reload);
}

TEST(run_options_renderer_flag)
{
    Options o;
    CHECK(o.renderer.empty());
    CHECK(parseArgs({"-renderer", "gpu"}, o));
    CHECK(o.renderer == "gpu");
    Options bad;
    CHECK(!parseArgs({"-renderer", "vulkan"}, bad));
    CHECK(!parseArgs({"-renderer"}, bad));
}

TEST(run_options_no_batching_flag)
{
    Options o;
    CHECK(o.batching);
    CHECK(parseArgs({"-no-batching"}, o));
    CHECK(!o.batching);
}

TEST(run_options_gpu_shapes_flag)
{
    Options o;
    CHECK(!o.gpu_shapes);
    CHECK(parseArgs({"-gpu-shapes"}, o));
    CHECK(o.gpu_shapes);
}

TEST(run_options_perf_csv_flag)
{
    Options o;
    CHECK(parseArgs({"-perf-csv", "perf.csv"}, o));
    CHECK(o.perf_csv == "perf.csv");
    Options o2;
    CHECK(!parseArgs({"-perf-csv"}, o2));
}

TEST(run_options_input_script_flag)
{
    Options o;
    CHECK(parseArgs({"-input-script", "menu.txt"}, o));
    CHECK(o.input_script == "menu.txt");
    Options o2;
    CHECK(!parseArgs({"-input-script"}, o2));
}

TEST(input_script_parses_the_wheel)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("10 wheel -2\n", ev, nullptr));
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].type == Type::Wheel && ev[0].value == -2.0f);
    CHECK(!input_script::parse("10 wheel\n", ev, nullptr));
    CHECK(!input_script::parse("10 wheel up\n", ev, nullptr));
}

#include "utils/gamepad_map.h"

TEST(input_script_parses_gamepad_events)
{
    std::vector<Event> ev;
    REQUIRE(input_script::parse("10 pad a\n11 paddown lb\n12 padaxis leftx -0.5\n13 padup lb\n", ev, nullptr));
    REQUIRE(ev.size() == 5);
    CHECK(ev[0].type == Type::PadDown && ev[0].button == gamepad::BTN_A);
    CHECK(ev[1].type == Type::PadDown && ev[1].button == gamepad::BTN_LB);
    CHECK(ev[2].type == Type::PadUp && ev[2].frame == 12);  // the release of "pad a"
    CHECK(ev[3].type == Type::PadAxis && ev[3].button == gamepad::AXIS_LX && ev[3].value == -0.5f);
    CHECK(ev[4].type == Type::PadUp && ev[4].button == gamepad::BTN_LB);
    CHECK(!input_script::parse("10 pad z\n", ev, nullptr));
    CHECK(!input_script::parse("10 padaxis leftx 2\n", ev, nullptr));
    CHECK(!input_script::parse("10 padaxis wheel 0.5\n", ev, nullptr));
}

TEST(gamepad_deadzone_rescales_from_zero)
{
    CHECK(gamepad::apply_deadzone(0.1f, 0.2f) == 0.0f);
    CHECK(gamepad::apply_deadzone(-0.2f, 0.2f) == 0.0f);
    CHECK(std::fabs(gamepad::apply_deadzone(0.6f, 0.2f) - 0.5f) < 1e-5f);
    CHECK(std::fabs(gamepad::apply_deadzone(-0.6f, 0.2f) + 0.5f) < 1e-5f);
    CHECK(gamepad::apply_deadzone(1.5f, 0.2f) == 1.0f);
}

TEST(gamepad_cursor_speed)
{
    gamepad::State s;
    gamepad::Settings set;
    s.axes[gamepad::AXIS_LX] = 1.0f;
    s.axes[gamepad::AXIS_LY] = -1.0f;
    gamepad::Output o = gamepad::map(s, set, 600.0f, 0.5f);
    CHECK(std::fabs(o.cursor_dx - 300.0f) < 1e-3f);  // full deflection: a screen height a second
    CHECK(std::fabs(o.cursor_dy + 300.0f) < 1e-3f);
    set.cursor_speed = 2.0f;
    s.axes[gamepad::AXIS_LX] = 0.6f;                   // half way past the dead zone: a quarter
    o = gamepad::map(s, set, 600.0f, 0.5f);
    CHECK(std::fabs(o.cursor_dx - 150.0f) < 1e-3f);
    s.axes[gamepad::AXIS_LX] = 0.1f;
    CHECK(gamepad::map(s, set, 600.0f, 0.5f).cursor_dx == 0.0f);
}

TEST(gamepad_layout)
{
    gamepad::State s;
    gamepad::Settings set;
    gamepad::Output o = gamepad::map(s, set, 600.0f, 0.016f);
    for (bool k : o.keys)
        CHECK(!k);                                    // a pad at rest presses nothing
    CHECK(!o.mouse[0] && !o.mouse[1] && !o.mouse[2]);
    s.buttons[gamepad::BTN_A] = s.buttons[gamepad::BTN_B] = true;
    s.buttons[gamepad::BTN_X] = s.buttons[gamepad::BTN_START] = true;
    s.axes[gamepad::AXIS_RT] = 0.8f;
    s.axes[gamepad::AXIS_RX] = -0.7f;
    s.axes[gamepad::AXIS_RY] = 0.3f;
    o = gamepad::map(s, set, 600.0f, 0.016f);
    CHECK(o.mouse[0] && o.mouse[2] && !o.mouse[1]);
    CHECK(o.keys[gamepad::KEY_ATTACK] && o.keys[gamepad::KEY_MENU]);
    CHECK(o.keys[gamepad::KEY_ZOOM_IN] && !o.keys[gamepad::KEY_ZOOM_OUT]);
    CHECK(o.keys[gamepad::KEY_SCROLL_LEFT] && !o.keys[gamepad::KEY_SCROLL_DOWN]);
    CHECK(!o.keys[gamepad::KEY_RUN] && !o.keys[gamepad::KEY_GUARD]);
}
