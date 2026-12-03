#define _POSIX_C_SOURCE 200809L
#include "VersusNet.h"
#include <time.h>
#include <stdio.h>
#include <stddef.h>
#include "Game.h"
#include "Backend/Joypad.h"
#include "Backend/Voice.h"
#include "MathUtil.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Object/Tails.h"

#define STALL_LIMIT_MS 8000 // (the other side's input has not come for this long: the session is dropped and the game goes on alone)

static NetPlay *session;

static void SleepMs(long ms) {
    struct timespec ts = { 0, ms * 1000000L };
    nanosleep(&ts, NULL);
}

// The state both machines must agree on (every 60th frame, in a level)
static uint32_t StateHash(void) {
    uint32_t h = random_seed.v;
    h = h * 31u + (uint16_t)player->x_pos.f.u;
    h = h * 31u + (uint16_t)player->y_pos.f.u;
    h = h * 31u + (uint16_t)TAILS_OBJ->x_pos.f.u;
    h = h * 31u + (uint16_t)TAILS_OBJ->y_pos.f.u;
    return h;
}

static bool Hook(uint8_t *pad1, uint8_t *pad2) {
    if (session == NULL)
        return false;
    const uint8_t local = Joypad_GetState1();
    if (gamemode == GameMode_Level && NetPlay_HashDue(session))
        NetPlay_ReportHash(session, StateHash());
    for (long waited = 0;; waited++) {
        NetPlay_Poll(session);
        if (NetPlay_Status(session) != NETPLAY_RUNNING) {
            fprintf(stderr, "versus session ended: %s\n", NetPlay_Reason(session));
            VersusNet_Release(); // (closed: the other side left, or the games went apart)
            return false;
        }
        if (NetPlay_Frame(session, local, pad1, pad2))
            return true;
        if (waited >= STALL_LIMIT_MS) {
            fprintf(stderr, "versus session ended: no input from the other side for %d ms\n", STALL_LIMIT_MS);
            VersusNet_Release();
            return false;
        }
        SleepMs(1);
    }
}

void VersusNet_Adopt(NetPlay *net) {
    VersusNet_Release();
    session = net;
    joypad_net_hook = Hook;
    Voice_Attach(net); // (the voice chat, if the Options screen has it on)
}

void VersusNet_Release(void) {
    joypad_net_hook = NULL;
    Voice_Detach();
    if (session != NULL) {
        NetPlay_Stop(session);
        NetPlay_Destroy(session);
        session = NULL;
    }
}

bool VersusNet_Active(void) {
    return session != NULL;
}
