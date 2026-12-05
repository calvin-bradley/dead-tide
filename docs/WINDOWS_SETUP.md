# Working on DEAD TIDE from a Windows PC

The build scripts are Linux scripts. On Windows the easy way to run them unchanged is WSL2 (a real Ubuntu running
inside Windows, with its windows showing on your desktop). You get: the code in VS Code, a PC build of the game
to try changes in seconds, and the Pi zip built and copied to Batocera with one command.

## 1. One-off setup (about 20 minutes)
1. Open PowerShell as administrator and run `wsl --install`, then restart. Pick a username/password when Ubuntu opens.
2. In the Ubuntu window:
   ```
   sudo apt update
   sudo apt install -y build-essential cmake git python3-pip python3-numpy python3-scipy python3-pil libsdl2-dev zip openssh-client
   ```
3. Install VS Code on Windows, then the "WSL" extension inside VS Code.
4. Get the code (once it's on GitHub; until then, the dead-tide.bundle file works the same way):
   ```
   git clone https://github.com/<your-username>/dead-tide.git
   cd dead-tide
   ./setup_deps.sh
   ```
5. Open it in VS Code: in the same Ubuntu window type `code .`

## 2. Everyday use
- See and edit the code: VS Code (`code .` from the dead-tide folder).
- Build and run on the PC: `./build.sh pc` then `build/deadtide-pc --windowed 1280 720`
- Build for the Pi and copy it over: `./build.sh deploy` (asks for the Batocera password, default `linux`)
- Watch the Pi's output live: `ssh root@batocera.local` then `tail -f /userdata/roms/ports/DeadTideLab/log.txt`
- Batocera's files from Windows Explorer: `\\BATOCERA\share`

## 3. Tips
- To skip typing the password every time: `ssh-keygen` (press Enter through it) then `ssh-copy-id root@batocera.local`.
- If `batocera.local` isn't found, use the Pi's IP address: `BATOCERA=192.168.x.x ./build.sh deploy`.
- The PC build runs through WSL's graphics layer, so it's fine for checking changes, but the Pi is the place to judge speed.
