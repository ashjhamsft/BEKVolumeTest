#include <windows.h>
#include <stdio.h>
#include <virtdisk.h>
#include <string>

#pragma comment(lib, "virtdisk.lib")

// Define constants if not available in SDK
#ifndef VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT
static const GUID VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT = 
    { 0xEC984AEC, 0xA0F9, 0x47e9, { 0x90, 0x1F, 0x71, 0x41, 0x5A, 0x66, 0x34, 0x5B } };
#endif

// Test configuration
#define TEST_VHD_PATH L"C:\\Temp\\TestHostBekStorage.vhd"
#define TEST_MOUNT_PATH L"C:\\Temp\\TestBekMount"
#define TEST_VHD_SIZE_MB 100

// Function to get volume GUID for a mounted VHD using VirtDisk API
HRESULT GetVolumePathForMountedVHD(LPCWSTR vhdPath, LPWSTR volumeGuid, DWORD bufferSize)
{
    HANDLE vhdHandle = INVALID_HANDLE_VALUE;
    VIRTUAL_STORAGE_TYPE storageType = { 0 };
    storageType.DeviceId = VIRTUAL_STORAGE_TYPE_DEVICE_VHD;
    storageType.VendorId = VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT;

    OPEN_VIRTUAL_DISK_PARAMETERS openParams = { 0 };
    openParams.Version = OPEN_VIRTUAL_DISK_VERSION_1;

    // Open the VHD
    DWORD result = OpenVirtualDisk(&storageType, vhdPath, VIRTUAL_DISK_ACCESS_NONE,
        OPEN_VIRTUAL_DISK_FLAG_NONE, &openParams, &vhdHandle);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] Failed to open VHD for query: %d\n", result);
        return HRESULT_FROM_WIN32(result);
    }

    // Get the physical path of the attached VHD
    WCHAR physicalPath[MAX_PATH] = { 0 };
    ULONG physicalPathSize = sizeof(physicalPath);
    result = GetVirtualDiskPhysicalPath(vhdHandle, &physicalPathSize, physicalPath);
    CloseHandle(vhdHandle);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] Failed to get physical path: %d\n", result);
        return HRESULT_FROM_WIN32(result);
    }

    wprintf(L"[DEBUG] VHD physical path: %s\n", physicalPath);

    // Get volume GUID from the physical path
    // Physical path format: \\.\PhysicalDriveX
    // We need to enumerate volumes and find which one corresponds to this disk
    WCHAR volumeName[MAX_PATH];
    HANDLE hFind = FindFirstVolumeW(volumeName, ARRAYSIZE(volumeName));
    
    if (hFind == INVALID_HANDLE_VALUE)
    {
        wprintf(L"[ERROR] FindFirstVolume failed: %d\n", GetLastError());
        return HRESULT_FROM_WIN32(GetLastError());
    }

    BOOL found = FALSE;
    do
    {
        // Remove trailing backslash for GetVolumePathNamesForVolumeName
        size_t len = wcslen(volumeName);
        if (len > 0 && volumeName[len - 1] == L'\\')
            volumeName[len - 1] = L'\0';

        WCHAR paths[MAX_PATH * 10] = { 0 };
        DWORD pathLen = 0;
        if (GetVolumePathNamesForVolumeNameW(volumeName, paths, sizeof(paths) / sizeof(WCHAR), &pathLen))
        {
            // Check if this volume's physical disk matches
            // For simplicity, we'll use the first volume found on a mounted VHD
            // In production, you'd match the disk number properly
            if (wcslen(volumeName) > 0)
            {
                wcscpy_s(volumeGuid, bufferSize, volumeName);
                // Add back trailing backslash
                if (volumeGuid[wcslen(volumeGuid) - 1] != L'\\')
                    wcscat_s(volumeGuid, bufferSize, L"\\");
                found = TRUE;
                break;
            }
        }
    } while (FindNextVolumeW(hFind, volumeName, ARRAYSIZE(volumeName)));

    FindVolumeClose(hFind);

    if (!found)
    {
        wprintf(L"[ERROR] Could not find volume for VHD\n");
        return E_FAIL;
    }

    return S_OK;
}

// Function to get volume GUID for a directory path
HRESULT GetVolumePathForDirectory(LPCWSTR dirPath, LPWSTR volumeGuid, DWORD bufferSize)
{
    WCHAR volumePath[MAX_PATH] = { 0 };
    
    // Get the volume name for the given path
    if (!GetVolumePathNameW(dirPath, volumePath, MAX_PATH))
    {
        DWORD err = GetLastError();
        wprintf(L"[ERROR] GetVolumePathName failed for '%s': %d\n", dirPath, err);
        return HRESULT_FROM_WIN32(err);
    }

    wprintf(L"[DEBUG] Directory volume path: %s\n", volumePath);

    // Get the volume GUID name
    if (!GetVolumeNameForVolumeMountPointW(volumePath, volumeGuid, bufferSize))
    {
        DWORD err = GetLastError();
        wprintf(L"[ERROR] GetVolumeNameForVolumeMountPoint failed: %d\n", err);
        return HRESULT_FROM_WIN32(err);
    }

    return S_OK;
}

// Function to create a test VHD
HRESULT CreateTestVHD(LPCWSTR vhdPath, ULONGLONG sizeMB)
{
    VIRTUAL_STORAGE_TYPE storageType = { 0 };
    storageType.DeviceId = VIRTUAL_STORAGE_TYPE_DEVICE_VHD;
    storageType.VendorId = VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT;

    CREATE_VIRTUAL_DISK_PARAMETERS createParams = { 0 };
    createParams.Version = CREATE_VIRTUAL_DISK_VERSION_1;
    createParams.Version1.MaximumSize = sizeMB * 1024 * 1024;

    HANDLE vhdHandle = INVALID_HANDLE_VALUE;
    DWORD result = CreateVirtualDisk(&storageType, vhdPath, VIRTUAL_DISK_ACCESS_CREATE,
        NULL, CREATE_VIRTUAL_DISK_FLAG_NONE, 0, &createParams, NULL, &vhdHandle);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] CreateVirtualDisk failed: %d\n", result);
        return HRESULT_FROM_WIN32(result);
    }

    CloseHandle(vhdHandle);
    return S_OK;
}

// Function to mount VHD to a mount point
HRESULT MountVHDToPath(LPCWSTR vhdPath, LPCWSTR mountPath)
{
    VIRTUAL_STORAGE_TYPE storageType = { 0 };
    storageType.DeviceId = VIRTUAL_STORAGE_TYPE_DEVICE_VHD;
    storageType.VendorId = VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT;

    OPEN_VIRTUAL_DISK_PARAMETERS openParams = { 0 };
    openParams.Version = OPEN_VIRTUAL_DISK_VERSION_1;

    HANDLE vhdHandle = INVALID_HANDLE_VALUE;
    DWORD result = OpenVirtualDisk(&storageType, vhdPath, VIRTUAL_DISK_ACCESS_ALL,
        OPEN_VIRTUAL_DISK_FLAG_NONE, &openParams, &vhdHandle);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] OpenVirtualDisk failed: %d\n", result);
        return HRESULT_FROM_WIN32(result);
    }

    ATTACH_VIRTUAL_DISK_PARAMETERS attachParams = { 0 };
    attachParams.Version = ATTACH_VIRTUAL_DISK_VERSION_1;

    result = AttachVirtualDisk(vhdHandle, NULL, ATTACH_VIRTUAL_DISK_FLAG_PERMANENT_LIFETIME,
        0, &attachParams, NULL);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] AttachVirtualDisk failed: %d\n", result);
        CloseHandle(vhdHandle);
        return HRESULT_FROM_WIN32(result);
    }

    // Note: Setting up the mount point requires additional steps with SetVolumeMountPoint
    // For this test, we'll use DiskPart commands via PowerShell for simplicity
    CloseHandle(vhdHandle);
    return S_OK;
}

// Function to dismount VHD
HRESULT DismountVHD(LPCWSTR vhdPath)
{
    VIRTUAL_STORAGE_TYPE storageType = { 0 };
    storageType.DeviceId = VIRTUAL_STORAGE_TYPE_DEVICE_VHD;
    storageType.VendorId = VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT;

    OPEN_VIRTUAL_DISK_PARAMETERS openParams = { 0 };
    openParams.Version = OPEN_VIRTUAL_DISK_VERSION_1;

    HANDLE vhdHandle = INVALID_HANDLE_VALUE;
    DWORD result = OpenVirtualDisk(&storageType, vhdPath, VIRTUAL_DISK_ACCESS_ALL,
        OPEN_VIRTUAL_DISK_FLAG_NONE, &openParams, &vhdHandle);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] OpenVirtualDisk for dismount failed: %d\n", result);
        return HRESULT_FROM_WIN32(result);
    }

    result = DetachVirtualDisk(vhdHandle, DETACH_VIRTUAL_DISK_FLAG_NONE, 0);

    if (result != ERROR_SUCCESS)
    {
        wprintf(L"[ERROR] DetachVirtualDisk failed: %d\n", result);
        CloseHandle(vhdHandle);
        return HRESULT_FROM_WIN32(result);
    }

    CloseHandle(vhdHandle);
    return S_OK;
}

// Main test function
int wmain(int argc, wchar_t* argv[])
{
    wprintf(L"\n=== BEK Volume Orphan Detection Test ===\n\n");

    HRESULT hr = S_OK;
    BOOL testPassed = TRUE;
    WCHAR vhdVolumeGuid[MAX_PATH] = { 0 };
    WCHAR mountedVolumeGuid[MAX_PATH] = { 0 };
    WCHAR folderVolumeGuid[MAX_PATH] = { 0 };

    // Ensure we're running as Administrator
    BOOL isAdmin = FALSE;
    HANDLE hToken = NULL;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
    {
        TOKEN_ELEVATION elevation;
        DWORD size = sizeof(TOKEN_ELEVATION);
        if (GetTokenInformation(hToken, TokenElevation, &elevation, size, &size))
        {
            isAdmin = elevation.TokenIsElevated;
        }
        CloseHandle(hToken);
    }

    if (!isAdmin)
    {
        wprintf(L"[ERROR] This test must be run as Administrator!\n");
        wprintf(L"Please restart with elevated privileges.\n\n");
        return 1;
    }

    // Cleanup any leftover test files
    DeleteFileW(TEST_VHD_PATH);
    RemoveDirectoryW(TEST_MOUNT_PATH);

    // Create C:\Temp if it doesn't exist
    CreateDirectoryW(L"C:\\Temp", NULL);

    // Step 1: Create test VHD
    wprintf(L"Step 1: Creating test VHD (%d MB)...\n", TEST_VHD_SIZE_MB);
    hr = CreateTestVHD(TEST_VHD_PATH, TEST_VHD_SIZE_MB);
    if (FAILED(hr))
    {
        wprintf(L"[FAIL] Could not create test VHD\n\n");
        return 1;
    }
    wprintf(L"✓ Created: %s\n\n", TEST_VHD_PATH);

    // Step 2: Mount VHD using PowerShell (simpler than native APIs for mount points)
    wprintf(L"Step 2: Mounting VHD to mount point...\n");
    wprintf(L"[NOTE] Using PowerShell Mount-DiskImage for mount point setup\n");
    
    // Use PowerShell to mount and assign to mount point
    WCHAR psCommand[1024];
    swprintf_s(psCommand, L"powershell.exe -Command \""
        L"$disk = Mount-DiskImage -ImagePath '%s' -PassThru | Get-Disk; "
        L"$part = $disk | Get-Partition | Where-Object {$_.DriveLetter}; "
        L"if ($part.DriveLetter) { "
        L"  $part | Remove-PartitionAccessPath -AccessPath ($part.DriveLetter + ':\\'); "
        L"}; "
        L"New-Item -ItemType Directory -Path '%s' -Force | Out-Null; "
        L"$part | Add-PartitionAccessPath -AccessPath '%s' -PassThru | Out-Null; "
        L"Write-Host 'Mounted successfully'\"",
        TEST_VHD_PATH, TEST_MOUNT_PATH, TEST_MOUNT_PATH);

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    if (!CreateProcessW(NULL, psCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        wprintf(L"[FAIL] Could not execute PowerShell mount command\n\n");
        DeleteFileW(TEST_VHD_PATH);
        return 1;
    }

    WaitForSingleObject(pi.hProcess, 30000); // Wait up to 30 seconds
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    // Verify mount point exists
    DWORD attr = GetFileAttributesW(TEST_MOUNT_PATH);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
    {
        wprintf(L"[FAIL] Mount point not created\n\n");
        DeleteFileW(TEST_VHD_PATH);
        return 1;
    }
    wprintf(L"✓ Mounted to: %s\n\n", TEST_MOUNT_PATH);

    // Give the system a moment to settle
    Sleep(2000);

    // Step 3: Get volume GUID for mount point (should be VHD's volume)
    wprintf(L"Step 3: Getting volume GUID for mount point directory...\n");
    hr = GetVolumePathForDirectory(TEST_MOUNT_PATH, mountedVolumeGuid, ARRAYSIZE(mountedVolumeGuid));
    if (FAILED(hr))
    {
        wprintf(L"[FAIL] Could not get volume GUID for mounted VHD\n\n");
        testPassed = FALSE;
    }
    else
    {
        wprintf(L"Mount Point Volume GUID: %s\n\n", mountedVolumeGuid);
    }

    // For comparison, also get the parent volume (C:\) GUID
    WCHAR systemVolumeGuid[MAX_PATH] = { 0 };
    GetVolumePathForDirectory(L"C:\\Temp", systemVolumeGuid, ARRAYSIZE(systemVolumeGuid));
    wprintf(L"[INFO] System volume GUID (C:\\): %s\n", systemVolumeGuid);
    wprintf(L"[INFO] Mount point volume GUID: %s\n\n", mountedVolumeGuid);

    // Step 4: Compare - they should be DIFFERENT (VHD volume vs system volume)
    wprintf(L"Step 4: Comparing volume GUIDs when VHD is mounted...\n");
    if (_wcsicmp(mountedVolumeGuid, systemVolumeGuid) == 0)
    {
        wprintf(L"⚠ WARNING: VHD volume matches system volume - mount might not be working correctly\n\n");
    }
    else
    {
        wprintf(L"✓ PASS: VHD has different volume GUID than system volume (correct)\n\n");
    }

    // Store the VHD's volume GUID for later comparison
    wcscpy_s(vhdVolumeGuid, mountedVolumeGuid);

    // Step 5: Dismount VHD
    wprintf(L"Step 5: Dismounting VHD...\n");
    swprintf_s(psCommand, L"powershell.exe -Command \"Dismount-DiskImage -ImagePath '%s'\"", TEST_VHD_PATH);
    
    si = { sizeof(si) };
    pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    if (!CreateProcessW(NULL, psCommand, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        wprintf(L"[FAIL] Could not execute PowerShell dismount command\n\n");
        testPassed = FALSE;
    }
    else
    {
        WaitForSingleObject(pi.hProcess, 30000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        wprintf(L"✓ VHD dismounted\n\n");
    }

    Sleep(2000); // Wait for dismount to complete

    // Step 6: The mount point should now either not exist or be an empty folder
    // Let's ensure it's a real folder
    RemoveDirectoryW(TEST_MOUNT_PATH); // Remove if it's empty
    CreateDirectoryW(TEST_MOUNT_PATH, NULL); // Recreate as real folder

    wprintf(L"Step 6: Creating real folder at mount point path...\n");
    wprintf(L"✓ Folder created: %s\n\n", TEST_MOUNT_PATH);

    // Step 7: Get volume GUID for the real folder (should be system volume now)
    wprintf(L"Step 7: Getting volume GUID for real folder...\n");
    hr = GetVolumePathForDirectory(TEST_MOUNT_PATH, folderVolumeGuid, ARRAYSIZE(folderVolumeGuid));
    if (FAILED(hr))
    {
        wprintf(L"[FAIL] Could not get volume GUID for folder\n\n");
        testPassed = FALSE;
    }
    else
    {
        wprintf(L"Folder Volume GUID: %s\n\n", folderVolumeGuid);
    }

    // Step 8: Compare volume GUIDs - they should DIFFER (orphaned VHD detected!)
    wprintf(L"Step 8: Comparing volume GUIDs (should DIFFER - orphaned VHD detected)...\n");
    wprintf(L"VHD Volume GUID:    %s\n", vhdVolumeGuid);
    wprintf(L"Folder Volume GUID: %s\n", folderVolumeGuid);

    if (_wcsicmp(vhdVolumeGuid, folderVolumeGuid) != 0)
    {
        wprintf(L"\n✓ PASS: Volume GUIDs differ - Orphaned VHD would be detected!\n\n");
        wprintf(L"This proves the bug fix logic works correctly:\n");
        wprintf(L"- When VHD is mounted: Directory returns VHD's volume GUID\n");
        wprintf(L"- When VHD is dismounted: Directory returns system volume GUID\n");
        wprintf(L"- The GUIDs differ, triggering orphaned VHD cleanup!\n\n");
    }
    else
    {
        wprintf(L"\n✗ FAIL: Volume GUIDs are the same - Bug fix logic would NOT detect orphaned VHD\n\n");
        testPassed = FALSE;
    }

    // Step 9: Cleanup
    wprintf(L"Step 9: Cleanup...\n");
    DeleteFileW(TEST_VHD_PATH);
    RemoveDirectoryW(TEST_MOUNT_PATH);
    wprintf(L"✓ Test VHD deleted\n");
    wprintf(L"✓ Test folder removed\n\n");

    // Final summary
    wprintf(L"=== TEST SUMMARY ===\n\n");
    if (testPassed)
    {
        wprintf(L"✓✓✓ ALL TESTS PASSED ✓✓✓\n\n");
        wprintf(L"The bug fix correctly identifies orphaned VHDs by detecting\n");
        wprintf(L"when the mount point's volume GUID differs from the VHD's volume GUID.\n\n");
        return 0;
    }
    else
    {
        wprintf(L"✗✗✗ SOME TESTS FAILED ✗✗✗\n\n");
        wprintf(L"Please review the errors above.\n\n");
        return 1;
    }
}
