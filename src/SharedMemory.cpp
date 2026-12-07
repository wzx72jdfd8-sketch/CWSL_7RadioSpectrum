#include "SharedMemory.h"
#include <stdio.h>

BOOL CSharedMemory::Create(const char* Name, DWORD Length, BOOL WriteAccess)
{
    char eName[MAX_PATH + 1];
    SECURITY_DESCRIPTOR* pSD;
    SECURITY_ATTRIBUTES* pSA;

    if (m_MapAddress != NULL) return FALSE;

    m_DataLength = Length;
    m_Length     = Length + m_PageSize;

    m_MapFile = CreateFileMappingA((HANDLE)(LONG_PTR)-1, NULL, PAGE_READWRITE, 0, m_Length, Name);
    if ((m_MapFile == NULL) || (GetLastError() == ERROR_ALREADY_EXISTS)) {
        if (m_MapFile != NULL) CloseHandle(m_MapFile);
        m_MapFile = NULL;
        m_Length = m_DataLength = 0;
        return FALSE;
    }

    m_MapAddress = MapViewOfFile(m_MapFile, FILE_MAP_WRITE, 0, 0, 0);
    if (m_MapAddress == NULL) {
        CloseHandle(m_MapFile);
        m_MapFile = NULL;
        m_Length = m_DataLength = 0;
        return FALSE;
    }

    m_pLength    = (DWORD*)((PBYTE)m_MapAddress + sizeof(SM_HDR));
    m_pCurrent   = (DWORD*)((PBYTE)m_pLength + sizeof(DWORD));
    m_pLastWrite = (DWORD*)((PBYTE)m_pCurrent + sizeof(DWORD));
    pSA = (SECURITY_ATTRIBUTES*)((PBYTE)m_pLastWrite + sizeof(DWORD));
    pSD = (SECURITY_DESCRIPTOR*)((PBYTE)pSA + sizeof(SECURITY_ATTRIBUTES));

    ZeroMemory(pSA, sizeof(SECURITY_ATTRIBUTES));
    ZeroMemory(pSD, SECURITY_DESCRIPTOR_MIN_LENGTH);
    pSA->nLength = sizeof(SECURITY_ATTRIBUTES);
    pSA->lpSecurityDescriptor = pSD;
    pSA->bInheritHandle = TRUE;
    if (!InitializeSecurityDescriptor(pSD, SECURITY_DESCRIPTOR_REVISION) ||
        !SetSecurityDescriptorDacl(pSD, TRUE, (PACL)NULL, FALSE)) {
        UnmapViewOfFile(m_MapAddress); m_MapAddress = NULL;
        CloseHandle(m_MapFile);        m_MapFile = NULL;
        m_Length = m_DataLength = 0;
        return FALSE;
    }

    sprintf(eName, "e%s", Name);
    m_Event = CreateEventA(pSA, TRUE, FALSE, eName);
    if ((m_Event == NULL) || (GetLastError() == ERROR_ALREADY_EXISTS)) {
        UnmapViewOfFile(m_MapAddress); m_MapAddress = NULL;
        CloseHandle(m_MapFile);        m_MapFile = NULL;
        m_Length = m_DataLength = 0;
        return FALSE;
    }

    m_Data          = (LPVOID)((BYTE*)m_MapAddress + m_PageSize);
    (*m_pLength)    = m_DataLength;
    (*m_pCurrent)   = 0L;
    m_Top = m_Current = (PBYTE)m_Data;
    m_Bot           = m_Top + m_DataLength;
    (*m_pLastWrite) = 0L;

    if (!WriteAccess) {
        DWORD dummy;
        VirtualProtect(m_MapAddress, m_Length, PAGE_READONLY, &dummy);
    }
    m_Write = WriteAccess;
    return TRUE;
}

BOOL CSharedMemory::Open(const char* Name, BOOL WriteAccess, char* ErrorInfo)
{
    char eName[MAX_PATH + 1];
    if (ErrorInfo != NULL) *ErrorInfo = '\0';
    if (m_MapAddress != NULL) {
        if (ErrorInfo) sprintf(ErrorInfo, "already mapped");
        return FALSE;
    }

    m_MapFile = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, Name);
    if (m_MapFile == NULL) {
        if (ErrorInfo) sprintf(ErrorInfo, "OpenFileMappingA %lu", GetLastError());
        return FALSE;
    }

    m_MapAddress = MapViewOfFile(m_MapFile, WriteAccess ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0);
    if (m_MapAddress == NULL) {
        if (ErrorInfo) sprintf(ErrorInfo, "MapViewOfFile %lu", GetLastError());
        CloseHandle(m_MapFile);
        m_MapFile = NULL;
        return FALSE;
    }

    sprintf(eName, "e%s", Name);
    m_Event = OpenEventA(EVENT_ALL_ACCESS, FALSE, eName);
    if (m_Event == NULL) {
        if (ErrorInfo) sprintf(ErrorInfo, "OpenEventA %lu", GetLastError());
        UnmapViewOfFile(m_MapAddress); m_MapAddress = NULL;
        CloseHandle(m_MapFile);        m_MapFile = NULL;
        return FALSE;
    }

    m_pLength    = (DWORD*)((PBYTE)m_MapAddress + sizeof(SM_HDR));
    m_pCurrent   = (DWORD*)((PBYTE)m_pLength + sizeof(DWORD));
    m_pLastWrite = (DWORD*)((PBYTE)m_pCurrent + sizeof(DWORD));

    m_DataLength = *m_pLength;
    m_Length     = m_DataLength + m_PageSize;
    m_Data       = (LPVOID)((BYTE*)m_MapAddress + m_PageSize);
    m_Top        = (PBYTE)m_Data;
    m_Bot        = m_Top + m_DataLength;
    m_Current    = m_Top + (*m_pCurrent);
    m_Write      = WriteAccess;
    return TRUE;
}

BOOL CSharedMemory::WaitForNewData(DWORD TimeOut)
{
    if (m_Write || (m_Event == NULL)) return FALSE;
    ResetEvent(m_Event);
    return (WaitForSingleObject(m_Event, TimeOut) != WAIT_TIMEOUT);
}

void CSharedMemory::BreakWaitForNewData(void)
{
    if (m_Event != NULL) SetEvent(m_Event);
}

BOOL CSharedMemory::Write(PBYTE Ptr, DWORD Len)
{
    DWORD bLen;
    if ((m_Event == NULL) || (!m_Write) || (Len > m_DataLength)) return FALSE;
    bLen = (DWORD)(m_Bot - m_Current);
    if (Len < bLen) {
        CopyMemory(m_Current, Ptr, Len);
        m_Current += Len;
    } else {
        CopyMemory(m_Current, Ptr, bLen);
        Ptr += bLen;
        Len -= bLen;
        m_Current = m_Top;
        if (Len > 0) {
            CopyMemory(m_Current, Ptr, Len);
            m_Current += Len;
        }
    }
    (*m_pLastWrite) = GetTickCount();
    (*m_pCurrent)   = (DWORD)(m_Current - m_Top);
    SetEvent(m_Event);
    return TRUE;
}

DWORD CSharedMemory::GetLastWrite(void)
{
    if (m_Event == NULL) return 0;
    return *m_pLastWrite;
}

DWORD CSharedMemory::BytesToRead(void)
{
    long len = (long)(m_Top + (*m_pCurrent) - m_Current);
    if (len < 0) len += (long)m_DataLength;
    return (DWORD)len;
}

DWORD CSharedMemory::ClearBytesToRead(void)
{
    PBYTE Current = m_Top + (*m_pCurrent);
    long len = (long)(Current - m_Current);
    if (len < 0) len += (long)m_DataLength;
    m_Current = Current;
    return (DWORD)len;
}

BOOL CSharedMemory::Read(PBYTE Ptr, DWORD Len)
{
    long dLen;
    DWORD bLen;
    if (m_Event == NULL) return FALSE;
    dLen = (long)(m_Top + (*m_pCurrent) - m_Current);
    if (dLen < 0) dLen += (long)m_DataLength;
    if ((long)Len > dLen) return FALSE;
    bLen = (DWORD)(m_Bot - m_Current);
    if (Len < bLen) {
        CopyMemory(Ptr, m_Current, Len);
        m_Current += Len;
    } else {
        CopyMemory(Ptr, m_Current, bLen);
        Ptr += bLen;
        Len -= bLen;
        m_Current = m_Top;
        if (Len > 0) {
            CopyMemory(Ptr, m_Current, Len);
            m_Current += Len;
        }
    }
    return TRUE;
}

void CSharedMemory::Close(void)
{
    if (m_MapAddress != NULL) { UnmapViewOfFile(m_MapAddress); m_MapAddress = NULL; }
    if (m_MapFile != NULL)    { CloseHandle(m_MapFile);        m_MapFile = NULL; }
    if (m_Event != NULL)      { CloseHandle(m_Event);          m_Event = NULL; }
    m_Data = NULL;
    m_Length = m_DataLength = 0;
}

CSharedMemory::CSharedMemory()
{
    SYSTEM_INFO SI;
    m_MapFile = NULL;
    m_MapAddress = m_Data = NULL;
    m_Length = m_DataLength = 0;
    m_Event = NULL;
    m_Write = FALSE;
    m_Top = m_Bot = m_Current = NULL;
    m_pLength = m_pCurrent = m_pLastWrite = NULL;
    GetSystemInfo(&SI);
    m_PageSize = SI.dwPageSize;
}
