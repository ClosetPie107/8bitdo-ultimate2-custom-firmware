# Using the Square Button in D-Input

[← Back to README](../README.md)

In D-Input mode, this firmware sends the **Square** button as an extra button: **button 16**. Stock firmware never sends it in this mode. You can use it with a remapping app, for example to take screenshots.

| Controller | Wired and Bluetooth | 2.4G |
| --- | --- | --- |
| **Ultimate 2 Wireless** | [Controller firmware](u2w-controller.md) | [Receiver](u2w-dongle.md) **and** [controller](u2w-controller.md) firmware |
| **Ultimate 2 Bluetooth** | [Controller firmware](u2bt-controller.md) | [Receiver firmware](u2bt-dongle.md) |

**Steam does not show this button**, so you can't map it in Steam Input. Steam uses SDL to read the controller, and SDL ignores button 16 on the Ultimate 2 because the official firmware never sends it. A remapping app can run next to Steam Input: Steam handles the game, and the app only handles Square.

## Example: Take Screenshots on Linux

With [Input Remapper](https://github.com/sezanzeb/input-remapper):

1. Select your controller and create a new preset.
2. Add an input, click **Record** and press **Square**. It shows up as `unknown (1, 319)`, which is correct.
3. Set the target to **keyboard** and type `KEY_SYSRQ` (Print Screen) as the output.
4. Click **Apply**. Turn on **Autoload** to use the preset every time.

Tested in a game with Steam Input on. With Steam Input off, a game may see two controllers, because Input Remapper adds a virtual copy of yours. We have not tested that.

## Windows

Apps that can read DirectInput button 16 should work, but we have not tested this.

## Good to Know

- Square is also used to map buttons on the controller itself, so your action also runs when you use those combos.
- In Switch mode, Square is **Capture**.
