#pragma once
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

import std;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.interfaces;
#include "shaderapi/IShaderDevice.h"
#include "inputsystem/InputEnums.h"

// Forward declare IRocketUI before using it
class IRocketUI;

namespace Rml
{
    class Element;
    class ElementDocument;
    class Context;
    class EventListener;
}

enum RocketDesinationContext_t
{
    ROCKET_CONTEXT_MENU,
    ROCKET_CONTEXT_HUD,
    ROCKET_CONTEXT_CURRENT, // whichever context is active.
};

inline IRocketUI* RocketUI()
{
    return g_pRocketUI;
}

// First refusal on every input event, before RmlUi sees it. Return true to consume.
// UI policy (which key opens what) belongs to the client, not here; see
// RocketConsole::Initialize.
//
// The duplicate IE_KeyCodeTyped the engine emits alongside every IE_ButtonPressed is
// filtered out first, so IE_KeyCodeTyped always means "key repeat".
typedef bool (*InputHookFn)(const InputEvent_t &event);

typedef void (*LoadDocumentFn)(void);
typedef void (*UnloadDocumentFn)(void);

class IRocketUI
{
public:
    //--------------------------------------------------------
    // Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
    //--------------------------------------------------------
    IRocketUI() = default;
    IRocketUI( const IRocketUI & ) = delete;
    IRocketUI &operator=( const IRocketUI & ) = delete;

    bool Connect();
    void Disconnect();
    InitReturnVal_t Init();
    void Shutdown();

    // Updates time mostly
    void RunFrame(float time);
    // Reload from Disk
    bool ReloadDocuments();

    // Feed input into UI
    bool HandleInputEvent(const InputEvent_t &event);

    // Install the predicate that decides whether the UI owns mouse/keyboard input.
    // Ownership is DERIVED (polled) rather than reference counted on purpose: a
    // panel that forgets to "release" cannot strand the game without input, because
    // nothing is stored here that could outlive the panel's own state.
    // Does the UI own the mouse right now? Derived from RmlUi: true while a visible
    // document allows pointer events (see rocketui/fonts.rcss's siblings -- passive
    // HUD documents declare `pointer-events: none`).
    bool IsConsumingInput(void);

    // Install the client's first-refusal input hook (see InputHookFn).
    void SetInputHook(InputHookFn hookFunc);

    // Document manipulation
    // The Load/Unload functions are for hot-reloading, they will be called on rocket_reload.
    // If you want reloading to work with your element, they must be set.
    Rml::ElementDocument *LoadDocumentFile(RocketDesinationContext_t ctx, const char *filepath,
            LoadDocumentFn loadDocumentFunc = nullptr, UnloadDocumentFn unloadDocumentFunc = nullptr);

    // Rendering is split so RmlUi stays single-threaded on the MAIN thread:
    //  * RecordHUD/RecordMenu run Context::Render() on the main thread and
    //    return an opaque command list (void*, actually a RocketCmdList*).
    //  * RenderHUDFrame/RenderMenuFrame take that list, replay it on the
    //    material-system render thread, and free it. Passing nullptr is a safe
    //    no-op. Ownership of the list transfers to the callee.
    void *RecordHUD();
    void *RecordMenu();
    void RenderHUDFrame(void *cmdList);
    void RenderMenuFrame(void *cmdList);

    // Access to the actual contexts in case you need something specific like data-bindings.
    Rml::Context* AccessHudContext();
    Rml::Context* AccessMenuContext();

    void AddDeviceDependentObject(IShaderDeviceDependentObject *pObject);
    void RemoveDeviceDependentObject(IShaderDeviceDependentObject *pObject);

    // NOTE: RmlUi is single-threaded and runs entirely on the MAIN thread here
    // (Update + input + Render-recording). Only recorded command lists cross to
    // the render thread, so NO external locking is needed to touch RmlUi
    // elements from the main thread.
};
