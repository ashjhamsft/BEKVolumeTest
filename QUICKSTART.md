# Quick Start Guide

Step-by-step instructions for running the BEK Volume Orphan Detection Test.

---

## Before You Start

**Check Prerequisites:**
- [ ] Running Windows 10/11 or Windows Server
- [ ] Have Administrator access
- [ ] Q: drive is accessible (check in File Explorer)
- [ ] Have 100MB free space on C: drive

**Note:** If Q: drive is not available, edit `test-bek-volume.ps1` line 24 and change `$mountPath = "Q:\testVHD"` to an available drive.

---

## Method 1: Using Batch File (Recommended)

This is the easiest method.

1. **Navigate to the test folder:**
   ```
   Open File Explorer → Go to Q:\BEKVolumeTest (or wherever you cloned the repo)
   ```

2. **Right-click on `RUN-TEST-AS-ADMIN.bat`**

3. **Select "Run as administrator"**

4. **Accept the UAC prompt** (User Account Control)

5. **Wait for the test:**
   - The test will pause twice for manual verification
   - You can open File Explorer to `Q:\testVHD` during pauses
   - Press any key to continue when ready

6. **Check results:**
   - Look for: `✓✓✓ ALL TESTS PASSED ✓✓✓`
   - Check the log file: `test-results-YYYYMMDD-HHMMSS.txt`

**Done!** If you see "ALL TESTS PASSED", the bug fix validation succeeded.

---

## Method 2: Using PowerShell

For users comfortable with PowerShell.

1. **Open PowerShell as Administrator:**
   - Press `Win + X`
   - Select "Windows PowerShell (Admin)" or "Terminal (Admin)"

2. **Navigate to the test folder:**
   ```powershell
   cd Q:\BEKVolumeTest
   ```

3. **Run the test:**
   ```powershell
   .\test-bek-volume.ps1
   ```

4. **Follow the prompts:**
   - Test will pause twice for verification
   - Press any key to continue at each pause

5. **Check results** in the terminal output or log file

---

## Method 3: Using C++ Executable

For testing the C++ implementation.

1. **Open PowerShell as Administrator**

2. **Navigate to the test folder:**
   ```powershell
   cd Q:\BEKVolumeTest
   ```

3. **Build the executable:**
   ```powershell
   .\build-standalone.ps1
   ```
   
   Output should show: `=== BUILD SUCCESSFUL ===`

4. **Run the test:**
   ```powershell
   .\bin\BEKVolumeTest.exe
   ```

**Note:** The C++ test does NOT pause for manual verification. Use the PowerShell test if you want to verify the VHD mounting manually.

---

## Understanding the Test Pauses

### Pause #1 - VHD is Mounted

When you see:
```
=== MANUAL VERIFICATION PAUSE ===
The VHD is now mounted at: Q:\testVHD
Press any key to continue...
```

**What to check:**
1. Open File Explorer → Navigate to `Q:\testVHD`
2. You should see it as a folder/volume with files
3. Open Disk Management (`diskmgmt.msc`):
   - Look for a 100MB disk labeled "BEKTest"
   - Shows as mounted to `Q:\testVHD`

**Press any key** when done checking.

### Pause #2 - Regular Folder (Orphaned Scenario)

When you see:
```
=== MANUAL VERIFICATION PAUSE #2 ===
The VHD has been dismounted. Q:\testVHD is now a REGULAR FOLDER
Press any key to continue...
```

**What to check:**
1. Open File Explorer → Navigate to `Q:\testVHD`
2. Now it's just an empty folder (no "BEKTest" label)
3. Refresh Disk Management:
   - The 100MB disk is GONE
   - This simulates the orphaned VHD scenario!

**Press any key** to let the test compare GUIDs and prove detection works.

---

## What Success Looks Like

The test log will show:

```
[2025-10-29 14:26:14] VHD Volume GUID:    \\?\Volume{ebf3f23c-0000-0000-0000-010000000000}\
[2025-10-29 14:26:14] Folder Volume GUID: \\?\Volume{60d82ea6-a9c6-48d0-bf27-5f287c410ab4}\
[2025-10-29 14:26:14] 
[2025-10-29 14:26:14] ✓ PASS: Volume GUIDs differ - Orphaned VHD would be detected!
[2025-10-29 14:26:14] 
[2025-10-29 14:26:14] This proves the bug fix logic works correctly:
[2025-10-29 14:26:14] - When VHD is mounted: Directory returns VHD's volume GUID
[2025-10-29 14:26:14] - When VHD is dismounted: Directory returns system volume GUID
[2025-10-29 14:26:14] - The GUIDs differ, triggering orphaned VHD cleanup!
[2025-10-29 14:26:15] 
[2025-10-29 14:26:15] ✓✓✓ ALL TESTS PASSED ✓✓✓
```

**Key Point:** The two GUIDs must be **different**. This proves the production bug fix can detect orphaned VHDs.

---

## Troubleshooting

### "This test must be run as Administrator"
**Solution:** Rerun using "Run as administrator" option.

### "Q: drive is not available"
**Solution:** 
1. Open `test-bek-volume.ps1` in a text editor
2. Find line 24: `$mountPath = "Q:\testVHD"`
3. Change to an available drive: `$mountPath = "D:\testVHD"`
4. Save and rerun

### "Cannot create VHD" or "Access Denied"
**Solutions:**
- Ensure C:\Temp folder exists
- Check you have 100MB+ free space on C:
- Verify Virtual Disk service is running:
  ```powershell
  Get-Service vds | Start-Service
  ```

### Test crashed, VHD still mounted
**Manual cleanup:**
```powershell
# Dismount the VHD
Dismount-VHD -Path "C:\Temp\TestHostBekStorage.vhd"

# Delete test files
Remove-Item "C:\Temp\TestHostBekStorage.vhd" -Force
Remove-Item "Q:\testVHD" -Recurse -Force
```

### "Test failed with exception"
**Check the log file** `test-results-*.txt` for detailed error messages including stack traces.

---

## Next Steps

After successful test:
1. ✅ Share the log file with your team as proof
2. ✅ Review [CONVERSATION_CONTEXT.md](CONVERSATION_CONTEXT.md) for complete bug fix details
3. ✅ Deploy the production bug fix with confidence!

---

**Questions?** Check the main [README.md](README.md) for more information.
