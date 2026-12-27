/* SOTTR-only cloth extension for the TR Reboot Hook Tool. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <detours.h>
#include "pose.c"
#include <stdio.h>
#include <wchar.h>
typedef unsigned char Byte;
typedef struct {Byte unused0[8]; Byte *owner; Byte unused1[8];Def *def; Byte unused2[16];int n;int pad;Byte **parts;} Cloth;
_Static_assert(offsetof(Cloth,parts)==0x38,"SOTTR cloth layout");
static void (*publish)(Cloth *);
static wchar_t statusFile[1024],configFile[1024];
static LARGE_INTEGER frequency;
static SRWLOCK lock=SRWLOCK_INIT;
#include "lower.c"
#define HEELZ_H2
#include "h2live.h"
#include "runtime.inc"
BOOL WINAPI DllMain(HMODULE self,DWORD reason,LPVOID reserved){
 (void)reserved;
 if(reason!=DLL_PROCESS_ATTACH)return TRUE;
 wchar_t path[1024];DWORD n=GetModuleFileNameW(NULL,path,1024);
 if(!n||n>=1024||!wcsrchr(path,L'\\')||_wcsicmp(wcsrchr(path,L'\\')+1,L"SOTTR.exe"))return TRUE;
 if(!setupPaths(self)||!QueryPerformanceFrequency(&frequency))return TRUE;
 if(n>=925)return TRUE;
 wcscpy(wcsrchr(path,L'\\')+1,L"bigfile._mod.asjm_high.000.000.nfo");
 hasSlots=hasHarness=GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
 if(!hasHarness)return TRUE;
 Byte *game=(Byte*)GetModuleHandleW(NULL);
 IMAGE_NT_HEADERS64 *pe=(IMAGE_NT_HEADERS64*)(game+((IMAGE_DOS_HEADER*)game)->e_lfanew);
 static const Byte entry[]={0x40,0x57,0x48,0x81,0xec,0xa0,0,0,0,0xf6,0x81,0xd8,0,0,0,8};
 static const Byte boneCopy[]={0x42,0x0f,0xb7,0x4c,0x08,0xf0,0x48,0xc1,0xe1,6,0x49,3,0xcc,0x66,0x0f,0x7f,1};
 if(pe->FileHeader.TimeDateStamp!=0x64ac5c46||pe->OptionalHeader.SizeOfImage!=0x4640000||
    memcmp(game+0x19e900,entry,sizeof(entry))||memcmp(game+0x19ec09,boneCopy,sizeof(boneCopy))){
   record("ASJM skipped. Game layout mismatch.\r\n");return TRUE;
 }
 publish=(void(*)(Cloth*))(game+0x19e900);
 LONG err=DetourTransactionBegin();
 if(!err){
  err=DetourAttach((PVOID*)&publish,(PVOID)clothPose);
  if(err)DetourTransactionAbort();else err=DetourTransactionCommit();
 }
 if(!err)hInstalled=hstart(game);
 record(err?"ASJM cloth callback unavailable.\r\n":hInstalled?
 "ASJM-B 0.5H + Heelz H2.8 shoes 50/160 | SOTTR 492 | cloth, motion, cinematic, camera and render callbacks installed | waiting for Tactical\r\n":
 "ASJM-B 0.5H | cloth installed | Heelz H2 unavailable, released\r\n");
 return TRUE;
}
