# Using NexiOS

## Getting around

| To do this | Do this |
|---|---|
| Unlock | swipe up on the lock screen |
| Go home | swipe up from the bottom bar |
| Recent apps | swipe up from the bottom bar and hold |
| Previous app | swipe sideways along the bottom bar |
| Back | swipe in from the left or right edge |
| All apps | swipe up on the home screen; pull down to close |
| Control centre | swipe down from the top right |
| Notifications | swipe down from the top left |
| Save a screen to Nexi Space | press and hold the bottom bar |

## Home and lock screen

- Hold an icon and drag it to move it. Drop one app on another to make a folder.
- Hold an empty part of the home screen to add widgets.
- **Search or ask** on the home screen finds apps, contacts, songs and files, then offers the web and Nexi AI.
- Hold the clock on the lock screen to edit it. Drag the clock to move it. The tabs change its style,
  size, colour, effects, widgets, buttons and alerts.
- **Depth**, under Effects, puts the scenery in front of the clock. It works on the Summit wallpaper.
- Settings, Personalisation, **Glass** turns glass off everywhere, or changes its style and tint.
- Settings, Personalisation has wallpapers, accent colours, and light and dark themes.

## Calls and texts

On a phone these need a working SIM and a compatible modem. In the emulator, use its
**Extended controls, Phone** page to send a test call or text.

- An incoming call opens at the top with **Decline** and **Answer** until you choose.
- Texts appear at the top, then stay in notifications. Tap one to open the conversation.

## Two apps at once

Open recent apps. **Split** and **Window** act on the card in the middle.

## Island

Calls, timers, music, file copies and recordings stay at the top while they run. Tap to open,
or hold for controls. Drag text onto it to carry it to another app.

## Nexi AI

Open the Nexi AI app and choose Anthropic, OpenAI, OpenRouter or a custom address, then enter your
own key. To remove Nexi AI from the whole phone, turn it off in Settings, Privacy. The provider may charge you. The spark button in the control centre asks about the app on
screen.

## Connect a computer

Nexi Link works with the test program in this repository; Solyra does not support it yet. The
computer and phone must be on the same network. A phone running in the emulator is behind the
emulator's own network, so this step is meant for a real phone.

1. On the computer, in `nexios/apps/nexios-android`, run `./gradlew :linkd:installDist`, then
   `linkd/build/install/linkd/bin/linkd`.
2. Type `pair`. A QR code appears.
3. On the phone, open Settings, Nexi Link, choose **Scan QR code** and point it at the code.

Type `help` in the program for its commands. Scanning has not been tested with a real camera. Link
has not had a security review, so do not use it for private files.

## Apps

Install an Android app by opening its APK in Files. The first time, tap **Settings** and turn on
**Allow from this source**. Google Play is not included, and some banking and streaming apps refuse to run on systems Google has not certified.
