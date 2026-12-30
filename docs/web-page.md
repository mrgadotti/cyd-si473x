# Web page

Wi-Fi is **off by default**, and while off nothing of the network stack runs. Turn it on in **SETUP > WI-FI** (page 10).

**First access**

1. Turn Wi-Fi on. A status window shows the state, the network and the address (**Status** on the same page reopens it).
   With no saved network the radio opens the access point `si473x-setup`, WPA2 password **`12345678`**.
2. Join `si473x-setup` with a phone or computer and open `http://192.168.4.1`. The device may warn that this network
   has no internet: stay on it.
3. On the **Wi-Fi** tab, tap **Scan for networks**, pick yours, enter its password and tap **Save and connect**.
4. Go back to your own network and open `http://si473x.local`. The Wi-Fi tab of the page shows the network and the
   address; use the IP address from the radio's status window if your device does not resolve `.local` names.

**Address.** `si473x` is the default name. Change it on SETUP > WI-FI NAME (page 11) or in **Radio address** on the
Wi-Fi tab: 1 to 32 letters, digits and hyphens, none at either end (a typed `.local` is dropped). It is also the name the
radio gives the router (DHCP, first 31 characters). Wi-Fi restarts, and the page is then at `http://<name>.local`. The
access point keeps its name, `si473x-setup`. "Reset to factory" returns to `si473x`; backup files do not hold the name.

The network can also be typed on the radio: **SSID** and **Password** on SETUP > WI-FI open a keyboard (SHOW reveals the
password while typing; a stored one is never shown). It is the same stored network the web page saves.

Once the radio has joined a network it reads the time from the internet (NTP) and shows a clock on the main pages, in
the offset of SETUP > USAGE **UTC offset** (default -3). It stays after Wi-Fi is turned off, until power-off; without a
synchronised time there is no clock.

If the saved network cannot be joined (15 s), or is lost for 30 s, the radio opens the access point again. While nobody
is connected to it, it retries the saved network every 2 minutes. MENU CLEAR (the RESET key of SETUP) turns Wi-Fi off;
"Reset to factory" also erases the saved network and passwords.

**The page**

| Tab | Does |
|-----|------|
| Radio | Frequency (MHz for FM and up to 30, else kHz), step up and down, seek, band, mode, step, filter bandwidth, volume, mute, AGC and attenuator |
| Stations | Lists the memory bank; stores, edits, deletes and tunes to a station |
| Backup | Downloads and imports the stations and the settings |
| Wi-Fi | Shows the connection, scans and joins a network |

| Radio, computer, dark | Stations, computer, light |
|---|---|
| ![Radio tab](screens/web-radio-dark-desktop.png) | ![Stations tab](screens/web-stations-light-desktop.png) |
| Backup, phone, dark | Wi-Fi, computer, light |
| ![Backup tab](screens/web-backup-dark-mobile.png) | ![Wi-Fi tab](screens/web-wifi-light-desktop.png) |

The web page screenshots are rendered against a mock server with sample data: the station names, the Wi-Fi networks
and the RDS text are invented, and no password is shown.

It works on phones and computers, with a dark and a light theme. The radio screen follows every change (a list, the
scope or SETUP is closed as BACK would close it), and the page follows changes made on the radio. While the radio asks
for a YES or calibrates the touch panel, changes are answered "the radio is busy".

**Backup files** are JSON:

- **Stations** (`si473x-stations.json`): the used slots of the memory bank. An import **replaces the whole bank**: slots
  not in the file are emptied.
- **Settings** (`si473x-settings.json`): the stored settings and the SI473x chip options. An import writes them and
  restarts the radio. The Wi-Fi network and password and the touch calibration are not in the file.

A file is checked as a whole (format, version, every value) before anything is written: a bad file changes nothing.

**Security**

- The page has **no login**: anyone on the same network can control the radio, read and replace its stations and
  settings, and change the network it joins. Use it on a network you trust.
- It is plain HTTP. In your own network's traffic, a Wi-Fi password typed on the page travels unencrypted inside that
  network.
- The access point password is public (`12345678`): anyone in range can join it while it is open, and then control the
  radio and change the network it joins. Turn Wi-Fi off when you are not using it.
- Other web sites open in your browser cannot drive the radio: requests must carry the radio's own name or address
  (`si473x` or the name you gave it, with or without `.local`, `.lan`, `.home`, `.home.arpa`, or an IP) and origin, and changes must be sent as JSON.
- The Wi-Fi password is never returned by the page nor written to a backup.
- Wi-Fi may add noise to weak signals, LW, MW and SW above all. Turn it off when you do not need it.

**Upgrading** from a build without Wi-Fi changes the partition table (`min_spiffs.csv`): upload with PlatformIO, which
writes the table too. Settings, memories and calibration stay.

