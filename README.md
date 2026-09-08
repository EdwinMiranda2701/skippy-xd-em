# Welcome to skippy-xd-em!

Skippy-xd-em is an enhanced fork of [skippy-xd](https://github.com/felixfung/skippy-xd), a lightweight, window-manager-agnostic window selector for the X server. It provides live previews for Alt-Tab-style switching, an Exposé-style window overview, and a view of all virtual desktops.

If you are looking for a slick and minimalistic window selector that turns every little grrrrh throughout the day into a little bit of a yay, skippy-xd-em may be for you. The [original project philosophy](https://github.com/felixfung/skippy-xd/wiki/Skippy-xd-philosophy) still applies.

Build and install skippy-xd-em from source. This project does not maintain
distribution packages or AppImage builds.

You need a C compiler, Meson 1.1.0 or newer, Ninja, pkg-config, and development
libraries for X11, Xcomposite, Xdamage, Xext, Xfixes, Xft, and Xrender.
The default build also requires giflib, libjpeg, libpng, zlib, and Xinerama.

Build, install, and run:

```
git clone https://github.com/EdwinMiranda2701/skippy-xd-em.git
cd skippy-xd-em
meson setup build
meson compile -C build
sudo meson install -C build

skippy-xd-em --start-daemon
skippy-xd-em --switch --next
skippy-xd-em --expose
skippy-xd-em --paging
```

When upgrading from skippy-xd, stop and uninstall the old executable before
installing skippy-xd-em. Existing configuration in
`~/.config/skippy-xd/skippy-xd.rc` remains supported as a fallback, but new
configuration should use `~/.config/skippy-xd-em/skippy-xd-em.rc`. At each
configuration level, the new path is checked before its legacy counterpart.

The default installation prefix is `/usr`, placing the executable in
`/usr/bin`, the man page in `/usr/share/man/man1`, and the system-wide
configuration in `/etc/xdg/skippy-xd-em.rc`. Pass Meson options such as
`--prefix` to `meson setup` to customize the installation.

And please! If you share our love for skippy-xd-em, please do:

* Use it! Nothing is more rewarding to developers than widespread adoption of the app.
* Share it! Tell others about the app. Showcase screenshots and videos.
* Improve it! Make suggestions on feature improvements. Report bugs and they will be fixed. If you are a coder, start hacking!
