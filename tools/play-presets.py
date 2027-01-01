#!/usr/bin/env python3
"""Copies the bundled visuals for the Google Play version, without those that have a swear word in their name.

The menu shows the names, so they count towards the age rating on Google Play. Every other version keeps them all.
To put them back: leave WORDS empty ("(?!)"), or take the 'play' lines out of core/build.gradle.

Usage: tools/play-presets.py <output folder>     what Gradle runs with -PprojectmDistribution=play
       tools/play-presets.py --list              the names that are left out
"""
import json
import os
import re
import shutil
import sys

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "core/src/main/assets")
WORDS = re.compile(r"fuck|shit|cunt|bitch|whore|slut|asshole|dickhead|dickless|dildo|bastard|orgasm|nipple|boob"
                   r"|(?<![a-z])(piss|wank|turd|dick(?![a-z])|cock(?![a-z])|sex(y|es)?(?![a-z]))", re.I)


def left_out(name):
    return WORDS.search(name) is not None


def main():
    names = os.listdir(os.path.join(ASSETS, "presets"))
    bad = sorted(n for n in names if left_out(n))
    if sys.argv[1:] == ["--list"]:
        print("\n".join(bad))
        return
    out = sys.argv[1]
    shutil.rmtree(out, ignore_errors=True)
    # The two manifests hold checksums of the full lists, and the app does not read them.
    shutil.copytree(ASSETS, out, ignore=lambda folder, files: [
        f for f in files if (os.path.basename(folder) == "presets" and left_out(f)) or f == "manifest.json"])
    drop = set(bad)

    def keep(path, name_of):
        path = os.path.join(out, path)
        with open(path, encoding="utf-8", newline="") as f:
            lines = f.read().split("\n")
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(line for line in lines if not line or name_of(line) not in drop))

    first = lambda line: line.split("\t")[0]
    keep("presets.idx", first)
    for genre in os.listdir(os.path.join(out, "preset-genres/genres")):
        keep("preset-genres/genres/" + genre, first)
    keep("preset-genres/presets.jsonl", lambda line: json.loads(line)["preset"])
    keep("preset-attributes/attributes.tsv", first)
    print("Google Play: %d visuals, %d left out for their names" % (len(names) - len(bad), len(bad)))


main()
