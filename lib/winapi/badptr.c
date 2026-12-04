// SPDX-License-Identifier: MIT

// SPDX-FileCopyrightText: 2020 Jannik Vogel
// SPDX-FileCopyrightText: 2026 ergo720

#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>

static BOOL HasWriteAccess (ULONG protect)
{
    if (protect & PAGE_GUARD) {
        return FALSE;
    }

    switch (protect & 0xFF) {
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:
    case PAGE_EXECUTE_READWRITE:
    case PAGE_EXECUTE_WRITECOPY:
        return TRUE;

    default:
        return FALSE;
    }
}

static BOOL HasReadAccess (ULONG protect)
{
    if (protect & PAGE_GUARD) {
        return FALSE;
    }

    switch (protect & 0xFF) {
    case PAGE_NOACCESS:
    case PAGE_EXECUTE:
        return FALSE;

    default:
        return TRUE;
    }
}

BOOL WINAPI IsBadWritePtr (LPVOID lp, UINT_PTR ucb)
{
    UINT_PTR addr, end;

    if (ucb == 0) {
        return FALSE;
    }

    if (!lp) {
        return TRUE;
    }

    addr = (UINT_PTR)lp;

    if ((addr + (ucb - 1)) < addr) {
        return TRUE;
    }

    end = addr + ucb;

    while (addr < end) {
        MEMORY_BASIC_INFORMATION mbi;
        UINT_PTR next;

        if (!NT_SUCCESS(NtQueryVirtualMemory((PVOID)addr, &mbi))) {
            return TRUE;
        }

        if ((mbi.State != MEM_COMMIT) || !HasWriteAccess(mbi.Protect)) {
            return TRUE;
        }

        next = (UINT_PTR)mbi.BaseAddress + mbi.RegionSize;
        if (next <= addr) {
            return TRUE;
        }

        addr = next;
    }

    return FALSE;
}

BOOL WINAPI IsBadReadPtr (const VOID *lp, UINT_PTR ucb)
{
    UINT_PTR addr, end;

    if (ucb == 0) {
        return FALSE;
    }

    if (!lp) {
        return TRUE;
    }

    addr = (UINT_PTR)lp;

    if ((addr + (ucb - 1)) < addr) {
        return TRUE;
    }

    end = addr + ucb;

    while (addr < end) {
        MEMORY_BASIC_INFORMATION mbi;
        UINT_PTR next;

        if (!NT_SUCCESS(NtQueryVirtualMemory((PVOID)addr, &mbi))) {
            return TRUE;
        }

        if ((mbi.State != MEM_COMMIT) || !HasReadAccess(mbi.Protect)) {
            return TRUE;
        }

        next = (UINT_PTR)mbi.BaseAddress + mbi.RegionSize;
        if (next <= addr) {
            return TRUE;
        }

        addr = next;
    }

    return FALSE;
}

BOOL WINAPI IsBadCodePtr (FARPROC lpfn)
{
    return IsBadReadPtr((LPVOID)lpfn, 1);
}

BOOL WINAPI IsBadStringPtrA (LPCSTR lpsz, UINT_PTR ucchMax)
{
    PBYTE addr;
    UINT_PTR remaining;

    if (ucchMax == 0) {
        return FALSE;
    }

    if (!lpsz) {
        return TRUE;
    }

    addr = (PBYTE)lpsz;
    remaining = ucchMax;

    while (remaining > 0) {
        MEMORY_BASIC_INFORMATION mbi;
        SIZE_T region_left;
        PBYTE next;

        if (!NT_SUCCESS(NtQueryVirtualMemory((PVOID)addr, &mbi))) {
            return TRUE;
        }

        if ((mbi.State != MEM_COMMIT) || !HasReadAccess(mbi.Protect)) {
            return TRUE;
        }

        next = (PBYTE)mbi.BaseAddress + mbi.RegionSize;
        if (next <= addr) {
            return TRUE;
        }
        region_left = next - addr;

        while ((region_left > 0) && (remaining > 0)) {
            if (*addr == 0) {
                return FALSE;
            }
            addr++;
            region_left--;
            remaining--;
        }
    }

    return FALSE;
}

BOOL WINAPI IsBadStringPtrW (LPCWSTR lpsz, UINT_PTR ucchMax)
{
    PBYTE addr;
    UINT_PTR remaining; // in WCHARs

    if (ucchMax == 0) {
        return FALSE;
    }

    if (!lpsz) {
        return TRUE;
    }

    addr = (PBYTE)lpsz;
    remaining = ucchMax;

    while (remaining > 0) {
        MEMORY_BASIC_INFORMATION mbi;
        SIZE_T region_left;
        PBYTE next;

        if (!NT_SUCCESS(NtQueryVirtualMemory((PVOID)addr, &mbi))) {
            return TRUE;
        }

        if ((mbi.State != MEM_COMMIT) || !HasReadAccess(mbi.Protect)) {
            return TRUE;
        }

        next = (PBYTE)mbi.BaseAddress + mbi.RegionSize;
        if (next <= addr) {
            return TRUE;
        }
        region_left = next - addr;

        // Consume whole WCHARs that fit entirely in this region
        while ((region_left >= sizeof(WCHAR)) && (remaining > 0)) {
            if (*(LPCWSTR)addr == 0) {
                return FALSE;
            }
            addr += sizeof(WCHAR);
            region_left -= sizeof(WCHAR);
            remaining--;
        }

        // The next WCHAR straddles into the following region
        if ((remaining > 0) && (region_left == 1)) {
            MEMORY_BASIC_INFORMATION mbi2;

            if (!NT_SUCCESS(NtQueryVirtualMemory((PVOID)(addr + 1), &mbi2))) {
                return TRUE;
            }

            if ((mbi2.State != MEM_COMMIT) || !HasReadAccess(mbi2.Protect)) {
                return TRUE;
            }

            if (*(LPCWSTR)addr == 0) {
                return FALSE;
            }
            addr += sizeof(WCHAR);
            remaining--;
        }
    }

    return FALSE;
}
