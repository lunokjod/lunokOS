# Camera on demand

Turns the TimerCamera-F into a camera on the network: it joins the wi-fi the board already has, serves HTTPS on 443 and announces itself with mDNS as _lunokcam._tcp, with the board's own name —the one the Bluetooth keyboard uses— so another lunokOS can find it and catalogue it. A 32-byte key, in base64url, is printed at start-up and is kept on the disk, and every endpoint carries it in the URL: /take_picture/ (a JPEG), /stream/ (MJPEG), /status/, /control/ (the sensor's knobs), /rotate_key/, /reboot/ and / (a page with the button). The camera sleeps by itself when nobody asks for a minute, because the cell is 270 mAh. No Bluetooth is added: the name comes from the eFuse.

## No page

It has no page of its own: it runs from the shell and says what it does on the console.

## Files

- `camera_on_demand.lua`
- `res/`: `icon.png`

## Boards

It is installed on `m5-timer-camera-f`.
It asks for `camera`, `net_wifi`, `net_web`, `net_mdns`.
