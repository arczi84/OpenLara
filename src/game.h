#ifndef H_GAME
#define H_GAME

#include "core.h"
#include "format.h"
#include "cache.h"
#include "inventory.h"
#include "level.h"
#include "ui.h"
#include "savegame.h"

#define MAX_CHEAT_SEQUENCE 8

namespace Game {
    Level      *level;
    Stream     *nextLevel;
    ControlKey cheatSeq[MAX_PLAYERS][MAX_CHEAT_SEQUENCE];

    void cheatControl(int32 playerIndex) {
        ControlKey key = Input::lastState[playerIndex];

        if (key == cMAX || !level || level->level.isTitle() || level->level.isCutsceneLevel()) return;
        const ControlKey CHEAT_ALL_WEAPONS_1[] = { cLook, cWeapon, cDash, cDuck, cDuck, cDash, cRoll, cLook };
        const ControlKey CHEAT_ALL_WEAPONS_2[] = { cWeapon, cLook, cWeapon, cLook, cWeapon, cLook, cWeapon, cLook };
        
        const ControlKey CHEAT_SKIP_LEVEL_1[]  = { cDuck, cDash, cLook, cRoll, cWeapon, cLook, cDash, cDuck };
        const ControlKey CHEAT_SKIP_LEVEL_2[]  = { cJump, cLook, cJump, cLook, cJump, cLook, cJump, cLook };

        const ControlKey CHEAT_DOZY_MODE[]     = { cWalk, cLook, cWalk, cLook, cWalk, cLook, cWalk, cLook };

        for (int i = 0; i < MAX_CHEAT_SEQUENCE - 1; i++)
            cheatSeq[playerIndex][i] = cheatSeq[playerIndex][i + 1];
        cheatSeq[playerIndex][MAX_CHEAT_SEQUENCE - 1] = key;

        #define CHECK_CHEAT(seq) (!memcmp(&cheatSeq[playerIndex][MAX_CHEAT_SEQUENCE - COUNT(seq)], seq, sizeof(seq)))

    // add all weapons
        if (CHECK_CHEAT(CHEAT_ALL_WEAPONS_1) || CHECK_CHEAT(CHEAT_ALL_WEAPONS_2))
        {
            inventory->addWeapons();
            level->playSound(TR::SND_SCREAM);
        }

    // skip level
        if (CHECK_CHEAT(CHEAT_SKIP_LEVEL_1) || CHECK_CHEAT(CHEAT_SKIP_LEVEL_2))
        {
            level->loadNextLevel();
        }

    // dozy mode
        if (CHECK_CHEAT(CHEAT_DOZY_MODE))
        {
            Lara *lara = (Lara*)level->getLara(playerIndex);
            if (lara) {
                lara->setDozy(true);
            }
        }
    }

    void startLevel(Stream *lvl) {
        TR::LevelID id = TR::LVL_MAX;
        if (level)
            id = level->level.id;

        Input::stopJoyVibration();

        bool playVideo = true;
        if (loadSlot != -1)
            playVideo = !saveSlots[loadSlot].isCheckpoint();

        delete level;
        level = new Level(*lvl);

        bool playLogo = level->level.isTitle() && id == TR::LVL_MAX;
        playVideo = playVideo && (id != level->level.id);

        if (level->level.isTitle() && id != TR::LVL_MAX && !TR::isGameEnded)
            playVideo = false;

        level->init(playLogo, playVideo);

        UI::game = level;
        #if !defined(INV_GAMEPAD_ONLY)
            UI::helpTipTime = 5.0f;
        #endif
        delete lvl;
    }
}

void loadLevelAsync(Stream *stream, void *userData) {
    if (!stream) {
        if (Game::level) Game::level->isEnded = false;
        return;
    }
    Game::nextLevel = stream;
}

#ifdef __AMIGA_OGLES2__
// Resolution IDs of settings version SETTINGS_VERSION_UNSORTED_RES
uint8 amigaResFromUnsorted(uint8 id) {
    static const uint8 ids[Core::Settings::AMIGA_RES_MAX] = { 0, 1, 2, 3, 6, 9, 4, 5, 7, 8, 10, 11, 12, 13, 14, 15 };
    return id < Core::Settings::AMIGA_RES_MAX ? ids[id] : uint8(Core::Settings::AMIGA_RES_640_480);
}
#endif

void loadSettings(Stream *stream, void *userData) {
    if (stream) {
        uint8 version;
        stream->read(version);
        if (version == SETTINGS_VERSION && stream->size == sizeof(Core::Settings))
            stream->raw((char*)&Core::settings + 1, stream->size - 1); // read settings data right after version number
#ifdef AMIGA_PORT
        else if (version == 7 && stream->size == OFFSETOF(Core::Settings, resolution)) {
            // Version 7 ended immediately before the new resolution byte.
            // Import its complete prefix so audio and controls are retained.
            stream->raw((char*)&Core::settings + 1, stream->size - 1);
            Core::settings.resolution = Core::Settings::AMIGA_RES_640_480;
        }
#endif
#ifdef __AMIGA_OGLES2__
        else if (version == SETTINGS_VERSION && stream->size == OFFSETOF(Core::Settings, msaa)) {
            // Written before the MSAA byte: keep everything, MSAA off.
            stream->raw((char*)&Core::settings + 1, stream->size - 1);
            Core::settings.msaa = 0;
        }
#endif
#ifdef __AMIGA_OGLES2__
        else if (version == SETTINGS_VERSION && stream->size == OFFSETOF(Core::Settings, showFPS)) {
            // Written before the Show FPS byte: keep everything, counter on.
            stream->raw((char*)&Core::settings + 1, stream->size - 1);
            Core::settings.showFPS = 1;
        }
#endif
#ifdef __AMIGA_OGLES2__
        else if (version == SETTINGS_VERSION_UNSORTED_RES && (stream->size == sizeof(Core::Settings) || stream->size == OFFSETOF(Core::Settings, showFPS) || stream->size == OFFSETOF(Core::Settings, msaa))) {
            // Before the resolution list was sorted: same data, old IDs.
            stream->raw((char*)&Core::settings + 1, stream->size - 1);
            if (stream->size <= OFFSETOF(Core::Settings, msaa))
                Core::settings.msaa = 0;
            if (stream->size <= OFFSETOF(Core::Settings, showFPS))
                Core::settings.showFPS = 1;
            Core::settings.resolution = amigaResFromUnsorted(Core::settings.resolution);
        }
#endif
        delete stream;
    }
#ifdef __AMIGA_OGLES2__
    if (Core::settings.showFPS > 1)
        Core::settings.showFPS = 1;
#endif

#ifdef __AMIGA_MINIGL__
    // MiniGL has no off-screen render targets.  Keep OpenLara's internal
    // scaling path disabled even when importing a settings file written by
    // the short-lived build that reused this byte for window resolution.
    Core::settings.detail.scale = Core::Settings::SCALE_100;
    if (Core::settings.detail.displaymode > Core::Settings::DM_FULLSCREEN)
        Core::settings.detail.displaymode = Core::Settings::DM_WINDOWED;
    if (Core::settings.resolution >= Core::Settings::AMIGA_RES_MAX)
        Core::settings.resolution = Core::Settings::AMIGA_RES_640_480;
#endif

#ifdef __AMIGA_OGLES2__
    if (Core::settings.detail.displaymode > Core::Settings::DM_FULLSCREEN)
        Core::settings.detail.displaymode = Core::Settings::DM_WINDOWED;
    if (Core::settings.resolution >= Core::Settings::AMIGA_RES_MAX)
        Core::settings.resolution = Core::Settings::AMIGA_RES_640_480;
    if (Core::settings.msaa > 1)
        Core::settings.msaa = 0;
#endif

    if (Core::settings.detail.stereo == Core::Settings::STEREO_VR) {
        osToggleVR(true);
    }

    Core::settings.version = SETTINGS_VERSION;
    Core::setVSync(Core::settings.detail.vsync != 0);
    GAPI::withFOG = Core::settings.detail.fog;
    Core::setChangeDisplayMode();

    #if defined(_GAPI_SW) || defined(_GAPI_GU)
        Core::settings.detail.filter   = Core::Settings::LOW;
        Core::settings.detail.lighting = Core::Settings::LOW;
        Core::settings.detail.shadows  = Core::Settings::LOW;
        Core::settings.detail.water    = Core::Settings::LOW;
    #endif

    shaderCache = new ShaderCache();
    Game::startLevel((Stream*)userData);
}

static bool userSlotsFileFound;

static void readUserSlotsAsync(Stream *stream, void *userData) {
    if (!stream)
        return; // no numbered saves yet
    userSlotsFileFound = true;
    readUserSlots(stream);
    delete stream;
}

static void importWriteAsync(Stream *stream, void *userData) {
    if (stream) {
        delete[] stream->data;
        delete stream;
    }
}

// the first start of the slot build: the current positions of savegame.dat (one
// per game, made by 5 / F5 or a crystal) are copied into the numbered slots, so the
// passport's slots show them; savegame.dat itself stays as it is
static void importOldSaves() {
    if (userSlotsFileFound)
        return;
    int imported = 0;
    for (int i = 0; i < saveSlots.length; i++) {
        const SaveSlot &s = saveSlots[i];
        if (!s.isCheckpoint())
            continue;
        int free = -1;
        for (int k = 0; k < USER_SLOTS && free < 0; k++)
            if (!userSlots[k].size)
                free = k;
        if (free < 0)
            break;
        UserSlot &u = userSlots[free];
        u.data   = new uint8[s.size];
        u.size   = s.size;
        u.number = ++userSlotCounter;
        memcpy(u.data, s.data, s.size);
        LOG("Import: savegame.dat current position (level %d) -> slot %d\n", int(s.getLevelID()), free + 1);
        imported++;
    }
    if (!imported)
        return;
    int size;
    uint8 *data = writeUserSlots(size);
    osWriteSlot(new Stream(USER_SLOTS_FILENAME, (const char*)data, size, importWriteAsync, NULL));
}

static void readSlotAsync(Stream *stream, void *userData) {
    if (!stream) {
        saveResult = SAVE_RESULT_ERROR;
        return;
    }

    readSaveSlots(stream);
    delete stream;

    saveResult = SAVE_RESULT_SUCCESS;
}

void readSlots() {
    ASSERT(saveResult != SAVE_RESULT_WAIT);

    if (saveResult == SAVE_RESULT_WAIT)
        return;

    LOG("Read Slots...\n");
    saveResult = SAVE_RESULT_WAIT;

    osReadSlot(new Stream(SAVE_FILENAME, NULL, 0, readSlotAsync, NULL));
    osReadSlot(new Stream(USER_SLOTS_FILENAME, NULL, 0, readUserSlotsAsync, NULL));
    importOldSaves(); // the reads above are done (synchronous on the Amiga and here)
}

namespace Game {

    void stopChannel(Sound::Sample *channel) {
        if (level) level->stopChannel(channel);
    }

    void init(Stream *lvl) {
        loadSlot    = -1;
        nextLevel   = NULL;
        shaderCache = NULL;
        level       = NULL;

        memset(cheatSeq, 0, sizeof(cheatSeq));

        Core::init();
        Sound::callback = stopChannel;

        if (lvl->size == -1) {
            delete lvl;
            Core::quit();
            return;
        }

        Core::settings.version = SETTINGS_READING;
        Stream::cacheRead(SETTINGS_FILE, loadSettings, lvl);
        readSlots();
    }

    void init(const char *lvlName = NULL) {
        #ifdef DEBUG_RENDER
            Debug::init();
        #endif
        char fileName[255];

        TR::isGameEnded = false;

        TR::Version version = TR::getGameVersion();
        if (!lvlName)
            TR::getGameLevelFile(fileName, version, TR::getTitleId(version));
        else
            strcpy(fileName, lvlName);

        inventory = new Inventory();

        init(new Stream(fileName));
    }

    void deinit() {
        freeSaveSlots();

        #ifdef DEBUG_RENDER
            Debug::deinit();
        #endif
        delete inventory;
        delete level;
        UI::deinit();
        delete shaderCache;
        Core::deinit();
    }

    void updateTick() {
        Input::update();
        Network::update();

        for (int32 i = 0; i < MAX_PLAYERS; i++)
        {
            if (level->players[i]) {
                cheatControl(i);
            }
        }

        // Only check for cStart if the inventory is not active.
        // Otherwise if cStart was binded to item selection key in inventory it would reset the player.
        if (!level->level.isTitle() && !inventory->isActive()) {
            if (Input::lastState[0] == cStart) level->addPlayer(0);
            if (Input::lastState[1] == cStart) level->addPlayer(1);
        }

        float dt = Core::deltaTime;
        if (Input::down[ikR]) // slow motion (for animation debugging)
            Core::deltaTime /= 10.0f;

        if (Input::down[ikT]) // fast motion
            for (int i = 0; i < 9; i++)
                level->update();

        level->update();

        Core::deltaTime = dt;
    }

    void quickSave() {
        if (!level || TR::isTitleLevel(level->level.id) || TR::isCutsceneLevel(level->level.id)) {
            return;
        }
        level->saveGame(level->level.id, true, false);
    }

    void quickLoad(bool forced = false) {
        if (!level) return;

        int slot = getSaveSlot(level->level.id, true);

        if (slot == -1) {
            slot = getSaveSlot(level->level.id, false);
        }

        if (slot > -1) {
            level->loadGame(slot);
            if (forced) {
                level->loadGame(slot);
                level->loadLevel(saveSlots[slot].getLevelID());
                level->loadNextLevelData();
                if (nextLevel) {
                    startLevel(nextLevel);
                    nextLevel = NULL;
                    inventory->titleTimer = 0.0f;
                }
            }
        }
    }

    bool update() {
    // async load for settings
        if (Core::settings.version == SETTINGS_READING)
            return true;

        PROFILE_MARKER("UPDATE");

        if (!Core::update())
            return false;

        float delta = Core::deltaTime;

        if (nextLevel) {
            startLevel(nextLevel);
            nextLevel = NULL;
        }

        if (level->isEnded)
            return true;

    #ifdef _DEBUG
        if (Input::down[ikF]) {
            level->flipMap();
            Input::down[ikF] = false;
        }
    #endif

    #ifdef _DEBUG_SHADERS
        if (Input::down[ikCtrl] && Input::down[ik1]) {
            delete shaderCache;
            shaderCache = new ShaderCache();
            Input::down[ik1] = false;
        }
    #endif

        // quick save: 5 or F5 (CD32 pad Play + L), or a slot of the passport's "Save Game" page
        if ((Input::down[ik5] || Input::down[ikF5] || inventory->pendingSave) && !inventory->isActive()) {
            if (level->players[0]->canSaveGame()) {
                if (inventory->pendingSave && inventory->pendingSlot >= 0)
                    level->saveUserSlot(inventory->pendingSlot);
                else
                    quickSave();
            }
            Input::down[ik5] = Input::down[ikF5] = false;
            inventory->pendingSave = false;
            inventory->pendingSlot = -1;
        }

        // quick load: 9 or F9 (CD32 pad Play + R)
        if ((Input::down[ik9] || Input::down[ikF9]) && !inventory->isActive()) {
            quickLoad();
            Input::down[ik9] = Input::down[ikF9] = false;
        }

        if (!level->level.isCutsceneLevel())
            delta = min(0.2f, delta);

        while (delta > EPS) {
            Core::deltaTime = min(delta, 1.0f / 30.0f);
            Game::updateTick();
            delta -= Core::deltaTime;
            if (Core::resetState) // resetTime was called
                break;
        }

        return true;
    }

    bool frameBegin() {
        if (Core::settings.version == SETTINGS_READING) return false;
        Core::reset();
        if (Core::beginFrame()) {
            level->renderPrepare();
            return true;
        }
        return false;
    }

    void frameRender() {
        if (Core::settings.version == SETTINGS_READING) return;

        PROFILE_MARKER("RENDER");
        PROFILE_TIMING(Core::stats.tFrame);

        level->render();
        #ifdef DEBUG_RENDER
            level->renderDebug();
        #endif    
    }

    void frameEnd() {
        if (Core::settings.version == SETTINGS_READING) return;

        UI::renderTouch();
        Core::endFrame();
    }

    bool render() {
        if (frameBegin()) {
            frameRender();
            frameEnd();
            return true;
        }
        return false;
    }
}

#endif
