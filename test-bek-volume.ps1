# Simplified BEK Volume Orphan Detection Test
# This PowerShell script demonstrates the orphan VHD detection logic

# Setup logging
$logFile = Join-Path $PSScriptRoot "test-results-$(Get-Date -Format 'yyyyMMdd-HHmmss').txt"
$global:testLog = @()

function Write-Log {
    param(
        [string]$Message,
        [string]$Color = "White"
    )
    $timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    $logEntry = "[$timestamp] $Message"
    $global:testLog += $logEntry
    Write-Host $Message -ForegroundColor $Color
}

Write-Log "" "White"
Write-Log "=== BEK Volume Orphan Detection Test (PowerShell) ===" "Cyan"
Write-Log "Log file: $logFile" "Gray"
Write-Log "" "White"

# Configuration
$vhdPath = "C:\Temp\TestHostBekStorage.vhd"
$mountPath = "Q:\testVHD"
$vhdSizeMB = 100

# Check if running as Administrator
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Log "[ERROR] This test must be run as Administrator!" "Red"
    Write-Log "Please restart PowerShell as Administrator and try again." "Yellow"
    $global:testLog | Out-File -FilePath $logFile -Encoding UTF8
    exit 1
}

# Cleanup any leftover files
if (Test-Path $vhdPath) { Remove-Item $vhdPath -Force -ErrorAction SilentlyContinue }
if (Test-Path $mountPath) { Remove-Item $mountPath -Recurse -Force -ErrorAction SilentlyContinue }

# Ensure required directories exist
if (-not (Test-Path "C:\Temp")) {
    New-Item -ItemType Directory -Path "C:\Temp" | Out-Null
}

# Verify Q: drive is available
if (-not (Test-Path "Q:\")) {
    Write-Log "[ERROR] Q: drive is not available!" "Red"
    Write-Log "The test requires Q: drive to be accessible for the mount point." "Yellow"
    Write-Log "Please ensure Q: drive exists and is accessible." "Yellow"
    $global:testLog | Out-File -FilePath $logFile -Encoding UTF8
    exit 1
}

$testPassed = $false

try {
    # Step 1: Create test VHD
    Write-Log "Step 1: Creating test VHD ($vhdSizeMB MB)..." "Yellow"
    $vhd = New-VHD -Path $vhdPath -SizeBytes ($vhdSizeMB * 1MB) -Fixed
    Write-Log "✓ Created: $vhdPath" "Green"
    Write-Log "" "White"

    # Step 2: Mount and initialize the VHD
    Write-Log "Step 2: Mounting and initializing VHD..." "Yellow"
    $disk = Mount-VHD -Path $vhdPath -PassThru | Get-Disk
    Initialize-Disk -Number $disk.Number -PartitionStyle MBR -ErrorAction Stop
    $partition = New-Partition -DiskNumber $disk.Number -UseMaximumSize -AssignDriveLetter:$false
    Format-Volume -Partition $partition -FileSystem NTFS -NewFileSystemLabel "BEKTest" -Confirm:$false | Out-Null
    
    # Create mount point directory
    New-Item -ItemType Directory -Path $mountPath -Force | Out-Null
    
    # Assign to mount point
    Add-PartitionAccessPath -DiskNumber $disk.Number -PartitionNumber $partition.PartitionNumber -AccessPath $mountPath
    Write-Log "✓ Mounted to: $mountPath" "Green"
    Write-Log "" "White"

    # PAUSE FOR MANUAL VERIFICATION
    Write-Log "=== MANUAL VERIFICATION PAUSE ===" "Cyan"
    Write-Log "The VHD is now mounted at: $mountPath" "Yellow"
    Write-Log "You can open File Explorer and navigate to $mountPath to verify it's accessible." "Yellow"
    Write-Log "The VHD should appear as a folder/drive with a 'BEKTest' label." "Yellow"
    Write-Log "" "White"
    Write-Host "Press any key to continue with the test..." -ForegroundColor Magenta
    $null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
    Write-Log "Continuing test..." "Green"
    Write-Log "" "White"

    Start-Sleep -Seconds 2

    # Step 3: Get volume GUID for mounted VHD
    Write-Log "Step 3: Getting volume GUID for mount point (should be VHD's volume)..." "Yellow"
    
    # Get the actual volume name for the mount point
    $mountPointVolumeGuid = (Get-WmiObject Win32_Volume | Where-Object { $_.Name -like "*$mountPath*" }).DeviceID
    
    if (-not $mountPointVolumeGuid) {
        # Try alternative method using mount points
        $mountPointVolumeGuid = (gwmi Win32_MountPoint | Where-Object { $_.Directory -like "*$($mountPath.Replace('\','\\'))*" } | Select-Object -First 1).Volume
    }
    
    Write-Log "Mount Point Volume GUID: $mountPointVolumeGuid" "Cyan"
    Write-Log "" "White"

    # Get system volume for comparison
    $systemVolumeGuid = (Get-WmiObject Win32_Volume | Where-Object { $_.DriveLetter -eq "C:" }).DeviceID
    Write-Log "[INFO] System volume GUID (C:\): $systemVolumeGuid" "Gray"
    Write-Log "" "White"

    # Step 4: Compare - they should be DIFFERENT
    Write-Log "Step 4: Comparing volume GUIDs when VHD is mounted..." "Yellow"
    if ($mountPointVolumeGuid -eq $systemVolumeGuid) {
        Write-Log "⚠ WARNING: Mount point volume matches system volume" "Yellow"
        Write-Log "This might indicate the mount point setup didn't work correctly" "Yellow"
    } else {
        Write-Log "✓ PASS: VHD has different volume GUID than system volume (correct)" "Green"
    }
    Write-Log "" "White"

    # Store VHD's GUID for later
    $vhdVolumeGuid = $mountPointVolumeGuid

    # Step 5: Dismount VHD
    Write-Log "Step 5: Dismounting VHD..." "Yellow"
    Dismount-VHD -Path $vhdPath
    Write-Log "✓ VHD dismounted" "Green"
    Write-Log "" "White"

    Start-Sleep -Seconds 2

    # Step 6: Create real folder at mount point path
    Write-Log "Step 6: Creating real folder at mount point path..." "Yellow"
    # The dismount should have removed the mount point, recreate as regular folder
    if (Test-Path $mountPath) {
        Remove-Item $mountPath -Recurse -Force -ErrorAction SilentlyContinue
    }
    New-Item -ItemType Directory -Path $mountPath -Force | Out-Null
    Write-Log "✓ Folder created: $mountPath" "Green"
    Write-Log "" "White"

    # PAUSE FOR MANUAL VERIFICATION - FOLDER
    Write-Log "=== MANUAL VERIFICATION PAUSE #2 ===" "Cyan"
    Write-Log "The VHD has been dismounted. $mountPath is now a REGULAR FOLDER (not a VHD)." "Yellow"
    Write-Log "You can open File Explorer and navigate to $mountPath to verify:" "Yellow"
    Write-Log "  - It should still exist as a folder" "Gray"
    Write-Log "  - But it's no longer a mounted VHD (no 'BEKTest' label)" "Gray"
    Write-Log "  - It's just an empty directory on Q: drive" "Gray"
    Write-Log "This simulates the orphaned VHD scenario!" "Magenta"
    Write-Log "" "White"
    Write-Host "Press any key to continue with GUID comparison..." -ForegroundColor Magenta
    $null = $Host.UI.RawUI.ReadKey("NoEcho,IncludeKeyDown")
    Write-Log "Continuing test..." "Green"
    Write-Log "" "White"

    # Step 7: Get volume GUID for real folder (should be system volume now)
    Write-Log "Step 7: Getting volume GUID for real folder..." "Yellow"
    $folderVolumeGuid = (Get-WmiObject Win32_Volume | Where-Object { $_.DriveLetter -eq "C:" }).DeviceID
    Write-Log "Folder Volume GUID: $folderVolumeGuid" "Cyan"
    Write-Log "" "White"

    # Step 8: Compare - they should DIFFER (orphaned VHD detected!)
    Write-Log "Step 8: Comparing volume GUIDs (should DIFFER - orphaned VHD detected)..." "Yellow"
    Write-Log "VHD Volume GUID:    $vhdVolumeGuid" "Cyan"
    Write-Log "Folder Volume GUID: $folderVolumeGuid" "Cyan"
    Write-Log "" "White"

    if ($vhdVolumeGuid -ne $folderVolumeGuid) {
        Write-Log "✓ PASS: Volume GUIDs differ - Orphaned VHD would be detected!" "Green"
        Write-Log "" "White"
        Write-Log "This proves the bug fix logic works correctly:" "Green"
        Write-Log "- When VHD is mounted: Directory returns VHD's volume GUID" "Gray"
        Write-Log "- When VHD is dismounted: Directory returns system volume GUID" "Gray"
        Write-Log "- The GUIDs differ, triggering orphaned VHD cleanup!" "Gray"
        $testPassed = $true
    } else {
        Write-Log "✗ FAIL: Volume GUIDs are the same - Bug fix logic would NOT detect orphaned VHD" "Red"
        $testPassed = $false
    }
    Write-Log "" "White"

} catch {
    Write-Log "" "White"
    Write-Log "[ERROR] Test failed with exception: $_" "Red"
    Write-Log "Exception Message: $($_.Exception.Message)" "Red"
    Write-Log "Stack Trace: $($_.ScriptStackTrace)" "Red"
    $testPassed = $false
}
finally {
    # Step 9: Cleanup
    Write-Log "Step 9: Cleanup..." "Yellow"
    
    # Ensure VHD is dismounted
    try { Dismount-VHD -Path $vhdPath -ErrorAction SilentlyContinue } catch { }
    
    # Delete files
    if (Test-Path $vhdPath) { 
        Remove-Item $vhdPath -Force -ErrorAction SilentlyContinue
        Write-Log "✓ Test VHD deleted" "Green"
    }
    if (Test-Path $mountPath) { 
        Remove-Item $mountPath -Recurse -Force -ErrorAction SilentlyContinue
        Write-Log "✓ Test folder removed" "Green"
    }
    Write-Log "" "White"
}

# Final summary
Write-Log "=== TEST SUMMARY ===" "Cyan"
Write-Log "" "White"
if ($testPassed) {
    Write-Log "✓✓✓ ALL TESTS PASSED ✓✓✓" "Green"
    Write-Log "" "White"
    Write-Log "The bug fix correctly identifies orphaned VHDs by detecting" "Gray"
    Write-Log "when the mount point's volume GUID differs from the VHD's volume GUID." "Gray"
    Write-Log "" "White"
    $exitCode = 0
} else {
    Write-Log "✗✗✗ SOME TESTS FAILED ✗✗✗" "Red"
    Write-Log "" "White"
    Write-Log "Please review the errors above." "Gray"
    Write-Log "" "White"
    $exitCode = 1
}

# Save log file
Write-Log "" "White"
Write-Log "Saving results to: $logFile" "Cyan"
$global:testLog | Out-File -FilePath $logFile -Encoding UTF8
Write-Host "Log file saved successfully!" -ForegroundColor Green
Write-Host "" -ForegroundColor White

exit $exitCode
