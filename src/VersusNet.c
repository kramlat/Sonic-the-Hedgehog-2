#define _POSIX_C_SOURCE 200809L
#include "VersusNet.h"
#include <time.h>
#include <stdio.h>
#include <stddef.h>
#include "Game.h"
#include "Backend/Joypad.h"
#include "Backend/Voice.h"
#include "Backend/VDP.h"
#include "Backend/MegaDrive.h"
#include <stdlib.h>
#include "MathUtil.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Object/Tails.h"

#define BANNER_AFTER_MS 500 // (a wait longer than this says so over the frozen picture)

int Input_HandleEvents(void); // (Backend/SDL2/Input.c)

static NetPlay *session;
static bool bannered;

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
    // Until the frame's pads are both there, the game stays where it is (both pictures frozen): a lost connection is made again and the match goes on where it was (NetPlay gives up after a minute)
    for (long waited = 0;; waited++) {
        NetPlay_Poll(session);
        const NetPlayStatus status = NetPlay_Status(session);
        if (status == NETPLAY_CLOSED || (status != NETPLAY_RUNNING && status != NETPLAY_RECONNECTING)) {
            fprintf(stderr, "versus session ended: %s\n", NetPlay_Reason(session));
            VersusNet_Release(); // (closed: the other side left for good, or the games went apart)
            return false;
        }
        if (status == NETPLAY_RUNNING && NetPlay_Frame(session, local, pad1, pad2)) {
            if (bannered) {
                Render_SetBanner(NULL);
                bannered = false;
            }
            return true;
        }
        if (status == NETPLAY_RECONNECTING || waited >= BANNER_AFTER_MS) {
            Render_SetBanner(status == NETPLAY_RECONNECTING ? "PLEASE WAIT\n\nthe connection dropped: reconnecting" : "PLEASE WAIT\n\nwaiting for the other player");
            bannered = true;
        }
        if (waited % 16 == 15 && Input_HandleEvents()) { // (the window is still answered: closing it quits)
            MegaDrive_Quit();
            exit(0);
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
    if (bannered) {
        Render_SetBanner(NULL);
        bannered = false;
    }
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
