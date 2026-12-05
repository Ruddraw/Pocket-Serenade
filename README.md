# Pocket Serenade

Turn an ESP32 desk gadget with a small screen and a buzzer into a long-distance love-note box.

Someone far away opens a private web page on their phone, picks a song and an animation, and writes a
short message (emoji included). Your gadget chimes. Tap it: the melody plays on the buzzer, the
animation runs on the screen, then the message appears. They can see which notes you've heard, and each
note deletes itself 24 hours after you play it.

It runs entirely on Cloudflare's free plan (no credit card), and the page they open is a plain web
page, so they install nothing.

Built for the **PikoBot** desk companion, and works with any ESP32 board wired the same way.

> Unofficial community firmware, not affiliated with or endorsed by the PikoBot makers.
> Flashing it **erases the firmware your device came with**. Step 3 shows how to back it up first.

## How it works

```
 their phone ──── private link ────▶  Cloudflare Worker + KV  ◀──── polls every 60 s ──── your ESP32
 (pick song,      (?k=your-key)      (stores the notes,                                  (chimes, plays
  write note)                          free plan)                                          on tap)
```

- `cloud/`: a Cloudflare Worker that serves the page and stores notes in Workers KV.
- `firmware/`: an Arduino sketch for the ESP32.

The secret key in the link is the only password. Anyone with the link can send you notes, so share it only
with the person it's for.

## What you need

**Hardware**

| Part | Notes |
|---|---|
| An ESP32 board | ESP32-C3, ESP32-S3 or classic ESP32. Tested on a PikoBot (ESP32-C3); the others are compile-tested. Needs 4 MB flash. |
| 128×64 I2C OLED | SH1106 (most 1.3" screens) or SSD1306 (most 0.96" screens). |
| Passive buzzer | Must be *passive* (the kind that can play different notes). An active buzzer only beeps one tone. |
| Touch pad or button | A TTP223 touch sensor, or any push button. |
| USB **data** cable | Some USB cables only charge. If your computer never sees the board, try another cable. |

**Software and accounts**

- A free [Cloudflare account](https://dash.cloudflare.com/sign-up). No card needed.
- [Node.js](https://nodejs.org) 18+ (for Cloudflare's `wrangler` tool)
- Python 3 (for the flash backup tool)
- [arduino-cli](https://arduino.github.io/arduino-cli/) (or the Arduino IDE)

## 1. Set up the cloud relay (once, about 10 minutes)

```sh
git clone https://github.com/Ruddraw/Pocket-Serenade.git
cd Pocket-Serenade/cloud

npx wrangler login                          # opens the browser; sign in to Cloudflare and click Allow
npx wrangler whoami                         # check this shows YOUR account before going on
npx wrangler kv namespace create NOTES      # prints an id like 5f0c...; copy it

cp wrangler.example.toml wrangler.toml      # then edit wrangler.toml:
                                            #   id      = the KV id you just copied
                                            #   TO_NAME = your name (their page says "Send a note to <your name>")
                                            #   name    = any worker name; it becomes part of the URL

openssl rand -hex 12                        # prints your secret key; save it somewhere safe
npx wrangler secret put KEY                 # paste that key when asked

npx wrangler deploy                         # prints your URL: https://<name>.<you>.workers.dev
```

Open `https://<name>.<you>.workers.dev/?k=<your key>` on your phone. You should see the page. That link is
what you send to your person. Without `?k=...`, the page loads but can't send or list anything.

`wrangler.toml` and the key never leave your computer, because both are git-ignored.

## 2. Configure the firmware

```sh
cd ../firmware
cp config.example.h config.h
```

Edit `config.h`:

- `PIKO_URL`: the URL from `wrangler deploy`, without `?k=`
- `PIKO_KEY`: your secret key
- `PIKO_SENDER`: the name of the person sending you notes. The screen shows "2 NEW from <their name>".
- **Hardware:** the defaults match a stock PikoBot. For your own board, set:

| Setting | What it is |
|---|---|
| `PIKO_TAP` | GPIO of the touch pad or button |
| `PIKO_TAP_ACTIVE_LOW` | `0` for a TTP223 touch pad (reads HIGH when touched); `1` for a button wired to GND, like a board's BOOT button |
| `PIKO_BUZZER` | GPIO of the passive buzzer |
| `PIKO_SDA`, `PIKO_SCL` | The OLED's I2C pins |
| `PIKO_DISPLAY` | `U8G2_SH1106_128X64_NONAME_F_HW_I2C` or `U8G2_SSD1306_128X64_NONAME_F_HW_I2C` |

Don't know your pins? Look for the board's pinout picture, or follow the traces from the screen and buzzer.
A screen that stays blank usually means swapped SDA/SCL or the wrong `PIKO_DISPLAY`.

## 3. Back up, then flash

Plug the board in and find its port: `/dev/cu.usbmodem*` or `/dev/cu.usbserial*` on macOS,
`/dev/ttyACM0` or `/dev/ttyUSB0` on Linux, `COM3` (or similar) on Windows.

**Back up the original firmware first.** This is the only way to go back:

```sh
pip3 install esptool
python3 -m esptool --port <PORT> read_flash 0 0x400000 factory_backup.bin
```

Keep `factory_backup.bin` private. It can contain your WiFi password.

Install the toolchain and flash:

```sh
arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install U8g2 WiFiManager ArduinoJson

arduino-cli compile --upload -p <PORT> --fqbn <FQBN> .
```

| Board | `<FQBN>` |
|---|---|
| ESP32-C3 (PikoBot) | `esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=no_ota` |
| ESP32-S3 | `esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=no_ota` |
| Classic ESP32 | `esp32:esp32:esp32:PartitionScheme=no_ota` |

`PartitionScheme=no_ota` matters: the sketch is about 1.3 MB, too big for the default layout.
Tested with ESP32 Arduino core 3.3.

**Upload fails or the port doesn't show up?** Hold **BOOT**, tap **RST** (or replug), release **BOOT**, and try again.

**To restore the original firmware:**
`python3 -m esptool --port <PORT> write_flash 0 factory_backup.bin`

## 4. Connect it to WiFi

On first boot the screen says **WIFI SETUP**.

1. On your phone, join the WiFi network `PIKO-Setup`.
2. A page opens. If it doesn't, browse to `192.168.4.1`.
3. Pick your home WiFi, enter its password, and save.

The device remembers it from then on. If it ever can't connect, it opens `PIKO-Setup` again.

## Using it

**On the gadget**
- **Idle screen:** shows "2 NEW from <their name>" when something is waiting, "2 from <their name> – tap to replay" once heard.
- **Tap:** plays the oldest unheard note first, then cycles through the rest.
- **Long message:** shows 4 lines at a time. Tap for the next page, or wait 30 s.
- **OFFLINE:** shows after 3 failed checks in a row; it keeps retrying every 10 s.

**On the page**
- Pick a song and an animation, write a message (up to 280 characters), and send.
- The emoji buttons under the message box are the ones the screen can draw. Other emoji are skipped on
  the device but still show on the page.
- The list underneath shows each note and whether it's been heard ✓.

**Notes expire** 24 hours after you first play them. Unplayed notes wait up to 30 days.

## Making it yours

- **Songs:** add them to `firmware/songs.h`. The format is `note+octave:length`, e.g.
  `"E5:8 D#5:8 E5:4. R:4"`, where `8` is an eighth note, `.` makes it dotted and `R` is a rest. Then add
  the name to `SONGS` in `cloud/src/page.html` **in the same position**. Melodies only: a buzzer plays
  one note at a time.
  Only add songs you're allowed to share before publishing a fork. The included ones are public domain.
- **Animations:** `ANIMS` in `firmware/songs.h` plus `ANIMS` in `page.html`, again in the same order.
- **Emoji:** 11×11 pixel art in `firmware/emoji.h`, plus the `EMOJI` list in `page.html`, same order.
- **Debug over USB serial** (115200 baud): send `t` to tap, or `e` to show an emoji test page.

After changing the firmware, flash again (step 3). After changing anything in `cloud/`, run `npx wrangler deploy`.

## Switching the site off

To stop new notes without deleting anything, add this to `[vars]` in `wrangler.toml`, then run
`npx wrangler deploy`:

```toml
CLOSED_MESSAGE = "Piko is taking a break."
```

Every link then shows only that message, and sending is refused. The device can't fetch notes
either, so its screen shows OFFLINE. Notes already stored still expire on their usual schedule.
Remove the line and deploy again to turn the site back on.

## Voice notes (experimental)

The relay also accepts voice notes up to 60 s, and `cloud/src/page.voice.html` is a page that records
them on the phone. To try it, change the import at the top of `cloud/src/index.js` to that file.
A stock passive buzzer can only just make out speech, though. Real voice needs an I2S amplifier
(such as a MAX98357A) and a small speaker, and that playback path isn't written yet.

## Cost and limits

Everything fits in Cloudflare's free plan, which can't bill you: if you go over a limit, requests fail
until the next day.

- The device checks every 60 s. Each check reads the note list plus one record per waiting note, so
  every waiting note costs about 1,440 reads a day. The free limit is 100,000 a day, so the relay holds
  at most 40 notes at once and answers "inbox full" (429) after that.
- Each note sent and each note played is one write. The free limit is 1,000 a day.

## Security notes

- **The link is the password.** If it leaks:
  1. Run `npx wrangler secret put KEY` with a new key.
  2. Update `PIKO_KEY` in `config.h`, then flash again.
  3. Send the new link.
- The device doesn't check the server's TLS certificate (`setInsecure`), so someone on your own WiFi could
  impersonate the relay. That's an accepted trade-off to keep setup simple.
- The `PIKO-Setup` hotspot has no password while it's open for setup.
- Turn on two-factor login for your Cloudflare account.
- Never commit `config.h`, `wrangler.toml`, a `.key` file or a flash backup. `.gitignore` already
  excludes them.

## License

[MIT](LICENSE)
