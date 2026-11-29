#ifndef H_SAVEGAME
#define H_SAVEGAME

#include "utils.h"

#define MAX_FLIPMAP_COUNT     32
#define MAX_TRACKS_COUNT      256

#define SAVE_FILENAME       "savegame.dat"
#define SAVE_MAGIC          FOURCC("OLS2")

enum SaveResult {
    SAVE_RESULT_SUCCESS,
    SAVE_RESULT_ERROR,
    SAVE_RESULT_WAIT,
};

struct SaveItem {
    uint16 type;
    uint16 count;
};

struct SaveStats {
    uint32 level:31;
    uint32 checkpoint:1;
    uint32 time;
    uint32 distance;
    uint32 secrets;
    uint32 pickups;
    uint32 mediUsed;
    uint32 ammoUsed;
    uint32 kills;
};

struct SaveEntity {
// base
    int32  x, y, z;
    uint16 rotation;
    uint16 type;
    uint16 flags;
    int16  timer;
// animation
    uint16 animIndex;
    uint16 animFrame;
// common
    uint16 room;
    uint16 extraSize;
    union Extra {
        struct {
            float  velX, velY, velZ;
            float  angleX;
            float  health;
            float  oxygen;
            float  stamina;
            float  poison;
            float  freeze;
            uint16 reserved;
            uint16 itemWeapon;
            uint16 itemHands;
            uint16 itemBack;
            uint16 itemHolster;
            union {
                struct { uint16 wet:1, burn:1; };
                uint16 value;
            } spec;
        } lara;
        struct {
            float  health;
            uint16 targetBox;
            union {
                struct { uint16 mood:3; };
                uint16 value;
            } spec;
        } enemy;
    } extra;
};

struct SaveState {
    struct ByteFlags {
        uint8 once:1, active:5, :2;
    };

    ByteFlags flipmaps[MAX_FLIPMAP_COUNT];
    ByteFlags tracks[MAX_TRACKS_COUNT];

    union {
        struct { uint32 track:8, flipped:1; };
        uint32 value;
    } flags;
};

struct SaveSlot {
    uint32 size;
    uint8  *data;

    TR::LevelID getLevelID() const {
        return TR::LevelID(((SaveStats*)data)->level);
    }

    bool isCheckpoint() const {
        return ((SaveStats*)data)->checkpoint;
    }

    static int cmp(const SaveSlot &a, const SaveSlot &b) {
        uint32 ia = *(uint32*)a.data; // level + checkpoint flag
        uint32 ib = *(uint32*)b.data;
        if (ia < ib) return -1;
        if (ia > ib) return +1;
        return 0;
    }
};

Array<SaveSlot> saveSlots;
SaveResult      saveResult;
int             loadSlot;
SaveStats       saveStats;

void freeSaveSlots() {
    for (int i = 0; i < saveSlots.length; i++)
        delete[] saveSlots[i].data;
    saveSlots.clear();
}

void readSaveSlots(Stream *stream) {
    uint32 magic;
    if (stream->size < 4 || stream->read(magic) != SAVE_MAGIC)
        return;

    freeSaveSlots();

    SaveSlot slot;
    while (stream->pos < stream->size) {
        stream->read(slot.size);
        stream->read(slot.data, slot.size);
        saveSlots.push(slot);
    }
}

uint8* writeSaveSlots(int &size) {
    size = 4;
    for (int i = 0; i < saveSlots.length; i++)
        size += 4 + saveSlots[i].size;

    uint8 *data = new uint8[size];
    uint8 *ptr  = data;

    uint32 *magic = (uint32*)ptr;
    ptr += sizeof(*magic);
    *magic = SAVE_MAGIC;

    for (int i = 0; i < saveSlots.length; i++) {
        SaveSlot &s = saveSlots[i];
        memcpy(ptr + 0, &s.size,  4);
        memcpy(ptr + 4, s.data,   s.size);
        ptr += 4 + s.size;
    }

    return data;
}

void removeSaveSlot(TR::LevelID levelID, bool checkpoint) {
    TR::Version version = TR::getGameVersionByLevel(levelID);

    for (int i = 0; i < saveSlots.length; i++) {
        SaveSlot &slot = saveSlots[i];

        TR::LevelID id = slot.getLevelID();

        if (TR::getGameVersionByLevel(id) != version)
            continue;

        if (slot.isCheckpoint() || (!checkpoint && levelID == id)) {
            delete[] slot.data;
            saveSlots.remove(i);
            i--;
            continue;
        }
    }
}

// numbered save slots of the passport (as in TR1 Remastered), kept in their own
// file so savegame.dat stays readable by older builds
#define USER_SLOTS          16
#define USER_SLOTS_FILENAME "saveslot.dat"
#define USER_SLOTS_MAGIC    FOURCC("OLU1")

struct UserSlot {
    uint32 size;   // 0 = empty
    uint32 number; // save counter shown next to the level name
    uint8  *data;  // checkpoint save (same layout as a SaveSlot)

    TR::LevelID getLevelID() const {
        return TR::LevelID(((SaveStats*)data)->level);
    }
};

UserSlot userSlots[USER_SLOTS];
uint32   userSlotCounter;

void readUserSlots(Stream *stream) {
    uint32 magic, count;
    if (stream->size < 12 || stream->read(magic) != USER_SLOTS_MAGIC)
        return;
    stream->read(userSlotCounter);
    stream->read(count);
    for (uint32 i = 0; i < count && stream->pos + 8 <= stream->size; i++) {
        uint32 size, number;
        stream->read(size);
        stream->read(number);
        if (size > uint32(stream->size - stream->pos))
            break;
        uint8 *data = size ? new uint8[size] : NULL;
        if (size)
            stream->read(data, size);
        if (i < USER_SLOTS) {
            delete[] userSlots[i].data;
            userSlots[i].size   = size;
            userSlots[i].number = number;
            userSlots[i].data   = data;
        } else
            delete[] data;
    }
}

uint8* writeUserSlots(int &size) {
    size = 12;
    for (int i = 0; i < USER_SLOTS; i++)
        size += 8 + userSlots[i].size;

    uint8 *data = new uint8[size];
    uint8 *ptr  = data;
    uint32 magic = USER_SLOTS_MAGIC, count = USER_SLOTS;
    memcpy(ptr, &magic, 4);           ptr += 4;
    memcpy(ptr, &userSlotCounter, 4); ptr += 4;
    memcpy(ptr, &count, 4);           ptr += 4;
    for (int i = 0; i < USER_SLOTS; i++) {
        memcpy(ptr, &userSlots[i].size, 4);   ptr += 4;
        memcpy(ptr, &userSlots[i].number, 4); ptr += 4;
        if (userSlots[i].size) {
            memcpy(ptr, userSlots[i].data, userSlots[i].size);
            ptr += userSlots[i].size;
        }
    }
    return data;
}

int getSaveSlot(TR::LevelID levelID, bool checkpoint) {
    TR::Version version = TR::getGameVersionByLevel(levelID);

    for (int i = 0; i < saveSlots.length; i++) {
        SaveSlot &slot = saveSlots[i];

        TR::LevelID id = slot.getLevelID();

        if (TR::getGameVersionByLevel(id) != version)
            continue;

        if ((checkpoint && slot.isCheckpoint()) || (!checkpoint && levelID == id))
            return i;
    }

    return -1;
}

#endif
