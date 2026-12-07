#pragma once
// SharedMemory.h — Win32 named file-mapping used by CWSL_Tee / CWSL_DIGI
// Always uses the ANSI mapping/event APIs: CWSL_Tee publishes 8-bit names
// such as "CWSL0Band" / "eCWSL0Band".

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

typedef struct {
    int SampleRate;
    int BlockInSamples;
    int L0;
} SM_HDR;

class CSharedMemory {
private:
    HANDLE  m_MapFile;
    LPVOID  m_MapAddress;
    DWORD   m_Length;
    LPVOID  m_Data;
    DWORD   m_DataLength;
    DWORD   m_PageSize;
    HANDLE  m_Event;
    BOOL    m_Write;
    PBYTE   m_Top;
    PBYTE   m_Bot;
    PBYTE   m_Current;
    DWORD*  m_pLength;
    DWORD*  m_pCurrent;
    DWORD*  m_pLastWrite;

public:
    BOOL Create(const char* Name, DWORD Length, BOOL WriteAccess = FALSE);
    BOOL Open(const char* Name, BOOL WriteAccess = FALSE, char* ErrorInfo = NULL);
    BOOL IsOpen(void) { return (m_MapAddress != NULL); }
    SM_HDR* GetHeader(void) { return (SM_HDR*)m_MapAddress; }
    HANDLE GetEvent(void) { return m_Event; }
    BOOL WaitForNewData(DWORD TimeOut = INFINITE);
    void BreakWaitForNewData(void);
    BOOL Write(PBYTE Ptr, DWORD Len);
    DWORD GetLastWrite(void);
    DWORD BytesToRead(void);
    DWORD ClearBytesToRead(void);
    BOOL Read(PBYTE Ptr, DWORD Len);
    void Close(void);
    CSharedMemory();
    ~CSharedMemory() { Close(); }
};
