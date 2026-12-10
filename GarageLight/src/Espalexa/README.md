# Espalexa (bundled copy)

This is a copy of [Espalexa](https://github.com/Aircoookie/Espalexa) by Christian Schwinne
(MIT license, see `LICENSE`), taken from the GitHub `master` branch on 2026-12-10.

Why it's bundled: the 2.7.0 release in the Arduino Library Manager builds each device's
Hue `uniqueid` as `<MAC>:00:11-<index>`. Alexa appears to treat devices that share that
prefix as one, so only one device is discovered (here, the first device was always
missing). The `master` branch uses `<MAC>-<index>-00:11`, which fixes that. Until a new
release reaches the Library Manager, the sketch uses this copy, so you don't need to
install the library.
