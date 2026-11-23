#pragma once

// The dedicated server executable's services for the engine. Defined by srcds
// (dedicated/sys_common.cpp); srceng defines stubs in launcher_main/main.cpp.
void DedicatedExports_Sys_Printf( const char *text );
void DedicatedExports_RunServer();
bool DedicatedExports_IsGuiDedicatedServer();
