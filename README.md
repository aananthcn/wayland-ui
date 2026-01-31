# wayland-ui


## Setup
### Weston Config
$ cat ~/.config/weston.ini 
```
[shell]
# Ensure we don't have panel/taskbars taking up space
panel-position=none

# This ensures the compositor doesn't force its own centering logic
# so your programmatic logic takes control
centering=false
```

### Installation
`sudo apt install libwayland-dev weston gcc`


## Build & Run
 * To compile:
   * g++ wayland_shm.cpp -lwayland-client -lrt -o wayland_shm
 * Open a new terminal and run `weston` there. This is should open a window.
 * Then go back to original terminal window and run this:
   * WAYLAND_DISPLAY=wayland-0 ./wayland_shm

After this you should see a bigger rectangle in black and a center rectangle showing different colors.
