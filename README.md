# BilibiliLink
<img src="logo.png" width="150" alt="the mod's logo" />

This mod shows a player's Bilibili account on their profile.

Bilibili UIDs are stored with the [User Data API](https://geode-sdk.org/mods/hiimjasmine00.user_data_api) instead of the profile's Custom field. The Custom field can be overwritten by other mods and libraries (such as Argon) for authentication, so it is not a safe place to keep a social account ID.

### Setting your Bilibili account
1. Open **Geode -> Mods -> Bilibili Link -> Settings**.
2. Click **Set Bilibili UID**.
3. Enter your numeric Bilibili UID and click **Save**.

For example, if your Bilibili space is `https://space.bilibili.com/125321175`, enter `125321175`. Other players with this mod will then see a Bilibili button in your profile's **My Socials** popup. The button opens your Bilibili space.

Use the **Clear** button in the same popup to remove your linked account.

> **Upgrading from v5:** older versions read the Bilibili UID from the profile's Custom field. That field is no longer used, so please set your UID again from the mod settings.

### Contact / Report Bugs
- Github: [Post an Issue](https://github.com/Naxrin/Bilibili-Link/issues)
- Discord: [Naxrin#6957](https://discordapp.com/users/414986613962309633)
- In-Game ID: [Naxrin](user:4759632)
