#pragma once
#include <windows.h>
#include <wchar.h>

// Panel verifies the installed resources and passes the active marker for
// this launch only. Do not decompress archives under the Windows loader lock.
static int enabledOutfit(const wchar_t *exe){
 wchar_t token[264],path[1024];
 DWORD n=GetEnvironmentVariableW(L"ASJM_OUTFIT_111",token,264);
 if(n<3||n>=264||token[0]<L'0'||token[0]>L'2'||token[1]!=L'|')return -1;
 const wchar_t *name=token+2,*slash=wcsrchr(exe,L'\\');
 size_t len=n-2;
 if(!slash||len<=25||wcspbrk(name,L"\\/:*?\"<>|")||
    _wcsnicmp(name,L"bigfile._mod.",13)||_wcsicmp(name+len-12,L".000.000.nfo"))return -1;
 size_t dir=(size_t)(slash-exe)+1;
 if(dir+len+3>1024)return -1;
 wmemcpy(path,exe,dir);
 wcscpy(path+dir,name);
 DWORD marker=GetFileAttributesW(path);
 if(marker==INVALID_FILE_ATTRIBUTES||(marker&FILE_ATTRIBUTE_DIRECTORY))return -1;
 wcscpy(path+dir+len-3,L"tiger");
 WIN32_FILE_ATTRIBUTE_DATA file;
 if(!GetFileAttributesExW(path,GetFileExInfoStandard,&file)||
    (file.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||!(file.nFileSizeLow||file.nFileSizeHigh))return -3;
 return token[0]-L'0';
}
