# Fixes to libultraship, applied to the untouched submodule each time CMake configures, before libultraship is
# added (CMakeLists.txt includes this file). Our own fixes to libultraship bugs live here, not in a fork: each is a
# set of exact one-line replacements, and each is offered upstream to Kenix3/libultraship. When upstream has a fix,
# its entry here goes. Line endings: file(READ) drops CRs, and file(WRITE) writes the host's own line endings (CRLF on
# Windows, as a Windows checkout has; LF elsewhere), so the text is handled without CRs and written as it is.
#
# Each replacement says how many times its text must be found. Already applied: skipped. Not found (a libultraship
# update changed the code): configuring stops, naming the fix, so it can be redone or dropped. A patched file is
# only rewritten when something changed, so builds stay incremental. `ignore = dirty` in .gitmodules keeps the
# patched submodule out of `git status`.

set(AMANN_LUS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libultraship")

# Count the occurrences of `needle` in `haystack` into `out`.
function(amann_count out haystack needle)
    string(LENGTH "${haystack}" before)
    string(REPLACE "${needle}" "" stripped "${haystack}")
    string(LENGTH "${stripped}" after)
    string(LENGTH "${needle}" len)
    math(EXPR n "(${before} - ${after}) / ${len}")
    set(${out} ${n} PARENT_SCOPE)
endfunction()

# Replace `old` with `new` (expected `count` times) in libultraship's `file`. `fix` names the fix for messages.
function(amann_lus_replace fix file old new count)
    set(path "${AMANN_LUS_DIR}/${file}")
    file(READ "${path}" content)
    string(REPLACE "\r" "" content "${content}")
    amann_count(done "${content}" "${new}")
    if(NOT done EQUAL count)
        amann_count(found "${content}" "${old}")
        if(NOT found EQUAL count OR NOT done EQUAL 0)
            message(FATAL_ERROR "libultraship fix \"${fix}\": ${file} doesn't have the code it changes (found ${found} "
                                "of ${count}, ${done} already changed). libultraship has changed: redo or drop the fix "
                                "in cmake/patch-libultraship.cmake.")
        endif()
        string(REPLACE "${old}" "${new}" content "${content}")
        message(STATUS "libultraship fix \"${fix}\": ${file} (${count} place(s))")
    endif()
    # written only if the bytes on disk would change (keeps builds incremental; also repairs a file whose line endings
    # an earlier version of this script broke): what file(WRITE) puts on disk has CRLF on Windows
    set(onDisk "${content}")
    if(CMAKE_HOST_WIN32)
        string(REPLACE "\n" "\r\n" onDisk "${content}")
    endif()
    file(SHA256 "${path}" before)
    string(SHA256 after "${onDisk}")
    if(NOT before STREQUAL after)
        file(WRITE "${path}" "${content}")
        file(SHA256 "${path}" written)
        if(NOT written STREQUAL after)
            message(FATAL_ERROR "libultraship fix \"${fix}\": ${file} wasn't written as expected (its line endings?). "
                                "Restore it with `git -C libultraship checkout -- ${file}` and build again. "
                                "If it happens again, please report it.")
        endif()
    endif()
endfunction()

# ---- Fix 1: tile loads read as block loads (found in A5 G3: the menu font's i, l, t, I) ----
# Fast3D's texture imports took "full image row size == loaded size" to mean a block load (GfxDpLoadBlock sets the
# row size to the whole size) and then stepped rows by the tile's own width. A tile load whose size happens to equal
# its image's row size (a 4x9 IA8 glyph from a 36-pixel-wide font sheet: 36 bytes) was read with the wrong stride:
# its first row right, the rest from further along the first row. Fast3D now records which kind of load it was.
set(fix "tile loads read as block loads")
amann_lus_replace("${fix}" "include/fast/interpreter.h"
    [=[        bool blended;]=]
    [=[        bool blended; bool from_block; /* ship-of-amann fix: loaded by GfxDpLoadBlock */]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[tmem_index].full_image_line_size_bytes = actual_line_bytes;]=]
    [=[tmem_index].full_image_line_size_bytes = actual_line_bytes; mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].from_block = true; /* ship-of-amann fix */]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[tmem_index].full_image_line_size_bytes = full_image_line_size_bytes;]=]
    [=[tmem_index].full_image_line_size_bytes = full_image_line_size_bytes; mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].from_block = false; /* ship-of-amann fix */]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[    loadtex.size_bytes = loadtex.orig_size_bytes = loadtex.line_size_bytes * h;]=]
    [=[    loadtex.size_bytes = loadtex.orig_size_bytes = loadtex.line_size_bytes * h; loadtex.from_block = false; /* ship-of-amann fix */]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[    if (fullImageLineSizeBytes == sizeBytes) {]=]
    [=[    if (mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].from_block && fullImageLineSizeBytes == sizeBytes) { /* ship-of-amann fix */]=] 6)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[    if (full_image_line_size_bytes == size_bytes) {]=]
    [=[    if (mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].from_block && full_image_line_size_bytes == size_bytes) { /* ship-of-amann fix */]=] 2)

# ---- Fix 2: one-row tile loads read with the texture memory's line width (found in A5 G5: the dialogue box) ----
# The texture imports choose a row width with GetEffectiveLineSize, which also takes "row size == loaded size" to
# mean a block load and then uses the tile's TMEM line (padded to 8 bytes). A tile load one row high whose image is
# as wide as the tile (the 1x1 IA8 BORG8_Pixel the game stretches into boxes) has exactly those sizes: its row was
# taken as 8 bytes, its height as 1 / 8 = 0 rows, and Fast3D skipped the empty texture, so the boxes were never
# drawn. For a tile load (fix 1's from_block) the row is the loaded width.
set(fix "one-row tile loads read with the TMEM line width")
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[static uint32_t GetEffectiveLineSize(uint32_t lineSizeBytes, uint32_t fullImageLineSizeBytes, uint32_t sizeBytes,]=]
    [=[static uint32_t GetEffectiveLineSize(bool tileLoad /* ship-of-amann fix */, uint32_t lineSizeBytes, uint32_t fullImageLineSizeBytes, uint32_t sizeBytes,]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[    if ((lineSizeBytes != sizeBytes || fullImageLineSizeBytes != sizeBytes) && lineSizeBytes > 0) {]=]
    [=[    if ((tileLoad || lineSizeBytes != sizeBytes || fullImageLineSizeBytes != sizeBytes) && lineSizeBytes > 0) { /* ship-of-amann fix */]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[GetEffectiveLineSize(line_size_bytes,]=]
    [=[GetEffectiveLineSize(!mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].from_block, line_size_bytes,]=] 3)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[GetEffectiveLineSize(lineSizeBytes,]=]
    [=[GetEffectiveLineSize(!mRdp->loaded_texture[mRdp->texture_tile[tile].tmem_index].from_block, lineSizeBytes,]=] 6)

# ---- Fix 3: textures of different shapes at one address share a cache entry (found in A5 G8: the party menu) ----
# Fast3D's texture cache told textures apart by address, format, palette and size in bytes, not by shape. The game
# draws a picture in strips (N64BorgImageDraw): as much of the visible width as fits in texture memory, so a picture
# partly scrolled in (the pause menu's pages) loads strips of other widths at the same addresses, and a 240x8 strip
# has as many bytes as a 320x6 one. Once the picture stood still, such strips came back from the cache with the old
# shape: bands of the party page's background repeated and shifted. The key now has the row length of the load and
# of the image it was loaded from.
set(fix "texture cache keys without the texture's shape")
amann_lus_replace("${fix}" "include/fast/interpreter.h"
    [=[    uint32_t size_bytes;

    bool operator==(const TextureCacheKey&) const noexcept = default;]=]
    [=[    uint32_t size_bytes;
    uint32_t line_size_bytes = 0, image_line_size_bytes = 0; /* ship-of-amann fix: the texture's shape */

    bool operator==(const TextureCacheKey&) const noexcept = default;]=] 1)
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[        key = { origAddr, {}, fmt, siz, paletteIndex, origSizeBytes };
    }
]=]
    [=[        key = { origAddr, {}, fmt, siz, paletteIndex, origSizeBytes };
    }
    key.line_size_bytes = mRdp->loaded_texture[tmemIdex].line_size_bytes; /* ship-of-amann fix */
    key.image_line_size_bytes = mRdp->loaded_texture[tmemIdex].full_image_line_size_bytes; /* ship-of-amann fix */
]=] 1)

# ---- Fix 4: the config file written once per mapping change (found in I4: the Controls page's Defaults) ----
# Every mapping's SaveToConfig ends in ConsoleVariable::Save, which rewrites all the CVars into the config and the
# file. Restoring a port's defaults adds some 60 mappings: 60 rewrites, a second's stall on Windows. The config can
# now hold its saves: while held, Save() only notes that one is due; the release writes once if so.
set(fix "config saves held while mappings change")
amann_lus_replace("${fix}" "include/ship/config/Config.h"
    [=[    /** @brief Flushes in-memory values to the config file on disk. */
    void Save();]=]
    [=[    /** @brief Flushes in-memory values to the config file on disk. */
    void Save();
    void HoldSaves();    /* ship-of-amann fix: Save() only notes that a save is due */
    void ReleaseSaves(); /* ship-of-amann fix: writes once if one was due */]=] 1)
amann_lus_replace("${fix}" "include/ship/config/Config.h"
    [=[    std::string mPath;]=]
    [=[    std::string mPath;
    int mSaveHolds = 0; bool mSaveDue = false; /* ship-of-amann fix */]=] 1)
amann_lus_replace("${fix}" "src/ship/config/Config.cpp"
    [=[void Config::Save() {
    std::ofstream file(mPath);]=]
    [=[void Config::HoldSaves() { /* ship-of-amann fix */
    mSaveHolds++;
}
void Config::ReleaseSaves() { /* ship-of-amann fix */
    if (mSaveHolds > 0) mSaveHolds--;
    if (mSaveHolds == 0 && mSaveDue) {
        mSaveDue = false;
        Save();
    }
}
void Config::Save() {
    if (mSaveHolds > 0) { /* ship-of-amann fix */
        mSaveDue = true;
        return;
    }
    std::ofstream file(mPath);]=] 1)

# ---- Fix 5: modify-vertex colours stopped the Debug build (found in K11o: the particles on the beach at (17,18)) ----
# gSPModifyVertex can change a loaded vertex's colour (G_MWO_POINT_RGBA) as well as its texture coordinates
# (G_MWO_POINT_ST); Fast3D handled only the coordinates and asserted on anything else. The game's particles
# (Particles.cpp) set their four corners' colours this way as they fade, so a Windows Debug build stopped where they
# were drawn. The colour is now written as the N64 does (r, g, b, a from the high byte down); the screen-position
# forms, which the game doesn't use, are left alone instead of asserting.
set(fix "modify-vertex colours")
amann_lus_replace("${fix}" "src/fast/interpreter.cpp"
    [=[    SUPPORT_CHECK(where == G_MWO_POINT_ST);

    int16_t s = (int16_t)(val >> 16);]=]
    [=[    if (where == G_MWO_POINT_RGBA) { /* ship-of-amann fix: vertex colours */
        LoadedVertex* cv = &mRsp->loaded_vertices[vtx_idx];
        cv->color.r = (uint8_t)(val >> 24);
        cv->color.g = (uint8_t)(val >> 16);
        cv->color.b = (uint8_t)(val >> 8);
        cv->color.a = (uint8_t)val;
        return;
    }
    if (where != G_MWO_POINT_ST) { /* ship-of-amann fix: screen-position forms left alone */
        return;
    }

    int16_t s = (int16_t)(val >> 16);]=] 1)

# ---- Fix 6: its own crash box (found in Q46, 2026-11-16: Jeremy's crash in the options) ----
# After an access violation libultraship showed "<app> has crashed. Please upload the logs to the support channel in
# discord." on top of the game's own box (OnLusCrash -> CrashMessage in port/main.cpp, which says where the report is
# and who to send it to). A tester saw only that generic box. The game's box is the only one now. (Kept to ourselves.)
set(fix "one crash box")
amann_lus_replace("${fix}" "src/ship/debug/CrashHandler.cpp"
    [=[    crashHandler->PrintStack(ex->ContextRecord);
    MessageBoxA(nullptr,
                (GetCrashAppName() + " has crashed. Please upload the logs to the support channel in discord.").c_str(),
                "Crash", MB_OK | MB_ICONERROR);]=]
    [=[    crashHandler->PrintStack(ex->ContextRecord);
    /* ship-of-amann fix: the game's crash callback shows the one box (where the report is, who to send it to) */]=] 1)

# ---- Fix 7: the ticked components' list freed before it was read (found in W08: two crashes in Context::Tick) ----
# Context::Tick looped over *mTickableComponents.Get(). Get() returns its own copy of the list, and in C++20 that copy is
# freed before the loop's first step, so three times a frame the loop read freed memory. That mostly went unseen; when
# another thread took the memory in between, the game stopped there (Jeremy's Debug build, 2026-11-05 and 11-06). The
# copy is now kept while the loop reads it. (ComponentHierarchyWindow.cpp has the same loop; the game never opens it.)
set(fix "the ticked components' list kept while it is read")
amann_lus_replace("${fix}" "src/ship/core/Context.cpp"
    [=[    for (const auto& tickable : *mTickableComponents.Get()) {]=]
    [=[    const auto tickables = mTickableComponents.Get(); /* ship-of-amann fix: kept while the loop reads it */
    for (const auto& tickable : *tickables) {]=] 1)

# ---- Fix 8: a sound stream that failed is opened again (2026-12-22) ----
# WasapiAudioPlayer opens its stream again when Windows' default device changes. A stream can also stop working with the
# default device staying the same (its format changed in the sound settings, another program taking it for itself, some
# PCs waking up): every call then failed until the game was closed, in silence. A call that fails now marks the stream
# as not open, and the next one opens it again. (The game asks a failing output less often: src/port/audio_out.cpp.)
set(fix "a failed sound stream opened again")
amann_lus_replace("${fix}" "src/ship/audio/WasapiAudioPlayer.cpp"
    [=[        SPDLOG_ERROR("WasapiAudioPlayer::Buffered failed: {}", e.what());
]=]
    [=[        SPDLOG_ERROR("WasapiAudioPlayer::Buffered failed: {}", e.what());
        mInitialized = false; /* ship-of-amann fix */
]=] 1)
amann_lus_replace("${fix}" "src/ship/audio/WasapiAudioPlayer.cpp"
    [=[    } catch (const HResultException& e) { SPDLOG_ERROR("WasapiAudioPlayer::DoPlay failed: {}", e.what()); }]=]
    [=[    } catch (const HResultException& e) {
        SPDLOG_ERROR("WasapiAudioPlayer::DoPlay failed: {}", e.what());
        mInitialized = false; /* ship-of-amann fix */
    }]=] 1)

# ---- Fix 9: a setting that isn't there taken as there (found 2026-12-22: F11 made its report and left full screen too) ----
# Config::Contains asks Nested(), which passes over the parts of a dotted name it can't find and gives what it had by
# then: for "Shortcuts.Fullscreen" with no Shortcuts, the whole config, and so "there". With any setting saved, every
# dotted name was there, and the port's defaults for the keys below were never set (port/main.cpp, SetWindowDefaults and
# StartLibultraship): F11, the bug report, stayed libultraship's full-screen key, and F2, the test panel, its key for
# catching the mouse. The name is now looked for as it is kept, flat: "/Shortcuts/Fullscreen".
set(fix "a setting that isn't there taken as there")
amann_lus_replace("${fix}" "src/ship/config/Config.cpp"
    [=[    return !Nested(key).is_null();]=]
    [=[    const std::string name = FormatNestedKey(key); /* ship-of-amann fix: Nested() finds something for any dotted key */
    if (!mFlattenedJson.is_object()) {
        return false;
    }
    for (const auto& [at, value] : mFlattenedJson.items()) {
        if (at == name || at.compare(0, name.size() + 1, name + "/") == 0) {
            return !value.is_null();
        }
    }
    return false;]=] 1)

# ---- Fix 10: Alt pressed alone stopped the game (its window only, not full screen) ----
# Alt (or F10) pressed and let go opens a window's menu in Windows, which then waits for a choice inside the window's own
# message: the picture and the sound stood still until a key or a click, and after ten seconds the freeze watchdog
# reported a freeze. The game has no menu there: the message is dropped, as SDL and GLFW do.
set(fix "Alt pressed alone stopped the game")
amann_lus_replace("${fix}" "src/fast/backends/gfx_dxgi.cpp"
    [=[        default:
            return DefWindowProcW(h_wnd, message, w_param, l_param);]=]
    [=[        case WM_SYSCOMMAND: /* ship-of-amann fix: no menu for Alt or F10 */
            if ((w_param & 0xFFF0) == SC_KEYMENU) {
                return 0;
            }
            return DefWindowProcW(h_wnd, message, w_param, l_param);
        default: /* (ship-of-amann) */
            return DefWindowProcW(h_wnd, message, w_param, l_param);]=] 1)
