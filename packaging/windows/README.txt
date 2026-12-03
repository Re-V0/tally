TALLY @VERSION@ for Windows (64-bit), portable

Nothing is installed by this program itself. It needs one thing from
Microsoft that this folder cannot carry by itself: the Visual C++ runtime.


1. Install the Visual C++ runtime (once per computer)

   Run vc_redist.x64.exe from this folder and follow its installer.
   It needs administrator rights.

   This build needs runtime version @RUNTIME_VERSION@ or newer, and
   vc_redist.x64.exe here is exactly that version. A Visual C++ runtime
   that other programs installed earlier may be older; run the installer
   anyway - it does nothing if a newer one is already there.

   Without it, tally.exe does not start and Windows names a missing
   VCRUNTIME140.dll or MSVCP140.dll, or the program closes right after
   starting.


2. Start the program

   Run tally.exe. The folder can live anywhere, also on a USB drive, but
   keep its contents together: tally.exe loads the files and subfolders
   next to it.

   At the first start TALLY asks to download the CLIP model it compares
   pictures with (335 MB, once, checked by its SHA-256). The models
   (CLIP and the optional WD14 add-on) are kept in your user profile in
   %LOCALAPPDATA%\tally, the cache in %LOCALAPPDATA%\cache\tally, the
   settings in the registry (HKEY_CURRENT_USER\Software\tally); none in
   this folder.


3. B.LAIR_QT

   TALLY learns from B.LAIR_QT's library and reads B.LAIR_QT's download
   folder from its settings, where B.LAIR_QT for Windows keeps them
   (%APPDATA%\blairqt and HKEY_CURRENT_USER\Software\blairqt). Without
   B.LAIR_QT it learns from the folders chosen in its settings, or uses
   the WD14 add-on alone.


4. Licenses

   TALLY is under the Mozilla Public License 2.0. This folder also
   carries Qt and Microsoft's ONNX Runtime: their licenses and where to
   get their source code are in licenses\NOTICE.txt.
