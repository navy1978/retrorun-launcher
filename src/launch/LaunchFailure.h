#pragma once
#include "RuntimeExitCodes.h"
inline const char* launchFailureMessage(int code){
    if(code<0)return "The emulator stopped unexpectedly.";
    switch(code){
    case RR_EXIT_ARGUMENTS:return "The emulator received invalid launch parameters.";
    case RR_EXIT_CORE_LOAD:return "The emulator core could not be loaded. Check that it is installed and compatible.";
    case RR_EXIT_CORE_ABI:return "The emulator core does not provide the required libretro interface.";
    case RR_EXIT_CONTENT_READ:return "The game file is missing, empty or could not be read.";
    case RR_EXIT_ARCHIVE:return "The archive could not be opened or extracted. Extract the game and try again.";
    case RR_EXIT_CONTENT_REJECTED:return "The emulator core rejected this game. Check the game format and any required BIOS.";
    case RR_EXIT_VIDEO:return "Video initialization failed.";
    case RR_EXIT_AUDIO:return "Audio initialization failed.";
    case RR_EXIT_STATE:return "The selected save state is no longer available.";
    case RR_EXIT_CORE_INIT:return "The emulator core could not initialize.";
    case RR_EXIT_PLATFORM:return "Device initialization failed.";
    case RR_EXIT_MEMORY:return "The emulator could not allocate memory.";
    case RR_EXIT_RUNTIME:return "The emulator stopped because of an internal error.";
    case 126:return "The game working directory could not be used.";
    case 127:return "The emulator executable could not be started.";
    default:return "The emulator stopped with an error.";
    }
}
