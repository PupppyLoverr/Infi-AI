#!/usr/bin/env python3
# conf.py Section Key Value: sets a key in ~/.config/nexiloop/shell.conf (and, with --both, the older
# ~/.config/cutefish/shell.conf), keeping the file's other keys.
import configparser, os, sys
args = [a for a in sys.argv[1:] if a != "--both"]
paths = ["~/.config/nexiloop/shell.conf"] + (["~/.config/cutefish/shell.conf"] if "--both" in sys.argv else [])
for p in paths:
    p = os.path.expanduser(p)
    c = configparser.ConfigParser(interpolation=None); c.optionxform = str; c.read(p)
    if not c.has_section(args[0]):
        c.add_section(args[0])
    c.set(args[0], args[1], args[2])
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w") as f:
        c.write(f, space_around_delimiters=False)
