CIC Apps - stick {version} ({mode})
====================================
Contents: {apps}

Prepare the stick
1. Use a USB stick formatted as FAT32 (MBR partition table), 4-32 GB.
2. Copy everything from this ZIP to the ROOT of the stick: the file copie_scr.sh
   and the folder CICAPPS must be at the top level, not inside another folder.
3. Eject the stick safely.

In the car
1. Park, ignition on (engine running is best). Wait until the CIC has fully
   started and the navigation map is shown.
2. Plug the stick into the USB port in the glovebox (not the armrest).
3. A status screen shows every step: compatibility check (read-only),
   backup to the stick, automatic updates of installed apps. Then the menu
   opens.
   If something does not match, a message with "Exit" is shown and nothing is
   changed. Controller not readable? Pull the stick to exit.
   Turn the controller to select, press to open, press and hold to go back.
   The tile "Close" returns to the BMW menu.

Install, update, uninstall (app stick)
- Tile "Manage": every app shows its version on the stick and on the CIC.
  Press an app to choose Install / Update / Uninstall, or use
  "Install / update all", then "Run" and confirm. The status screen shows the
  progress, then the result. A backup is saved to the stick first.
- Apps are installed to /mnt/hbdebug/cicapps on the CIC hard disk only.
  Updates keep your data. Afterwards the small start stick is enough.

Other sticks
- Start stick: starts the apps installed on the CIC.
- Uninstall stick: removes CIC Apps and its data from the CIC.
- Emergency stick: gives screen and controller back to the BMW menu and clears
  the crash lock. Use it if the CIC Apps screen stays visible.
- Test stick: records 90 seconds of data after checks. Stay parked. BMW priority
  or uncertain states can suppress the display and the final message. Do not
  use the controller. No gear change needed. Allow USB writes to finish.
  Flash copying on the analysis stick takes considerably longer.

If something goes wrong
- Nothing happens: stick plugged in before the CIC had started, wrong USB port,
  not FAT32/MBR, or the files are not in the root of the stick.
- Screen stuck: pull the stick, then use the emergency stick. As a last resort
  restart the CIC (press and hold the radio on/off button for about 30 s).
- Log files for troubleshooting are written to CICAPPS/LOG on the stick.

Independent hobby project, not affiliated with BMW. Use at your own risk.
https://namelsmissing.github.io/cic-apps/
