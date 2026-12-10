# Using the graphical installer

Open `CSFIX-SETUP.exe`. **Discover** examines common game containers and Steam library metadata on local drives. **Browse folder** opens the Windows folder picker for a portable or custom installation. Select a configuration row to see its full path or the diagnostic that made it unavailable.

![Working native installer previewing an import into a synthetic Classic installation](images/favorites-installer.png)

This capture shows the actual Windows interface during its native integration test. The selected file had two favorite records for one endpoint. The TXT file offered three endpoints, one already present. The result has three unique favorites and preserves one history entry.

## Preview and apply

1. Select the intended row. When several files validate, use installation-specific evidence to identify which the game reads. **Game folder** and **Config folder** open the selected directories in Explorer.
2. Use **Choose file** for a TXT list or compatible VDF. **Clear** returns to repairing the existing favorites alone.
3. Choose **Preview changes**. Review the counts, omitted donor history, target path and source/result SHA-256 values. Changing the selection or input invalidates the preview.
4. Close the target game. **Apply preview** saves the reviewed bytes after checking the source again. The progress bar is active during discovery, validation and file operations. A completed write reports its verified backup path. Identical results leave Apply disabled.

## Restore

Select the same configuration row and choose **Restore backup**. The Windows file picker opens in its configuration directory. Select a `.csfix-….bak` file created by this installer. Inspect the restore preview, then choose **Restore preview**. Restoration saves the displaced configuration in a new verified backup.

The native tests supply synthetic file and folder selections to the GUI and exercise the real controls, worker, parser and filesystem transaction. Interactive use of the Windows shell pickers and launching Explorer were outside the automated test.
