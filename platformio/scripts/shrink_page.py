"""Leaves out of the settings page what only its readers need: indentation,
blank lines and the comments that have lines to themselves. 6 KB of flash.
Run by embed_portal.py; by hand it prints the page the firmware serves:

    python shrink_page.py ../data/portal.html > page.html
"""
import re
import sys


def shrink(page):
    """The page (bytes) without them. Line ends stay, as scripts need them."""
    text = page.decode("utf-8").replace("\r\n", "\n")
    text = re.sub(r"(?m)^[ \t]*<!--.*?-->[ \t]*\n", "", text, flags=re.S)
    text = re.sub(r"(?m)^[ \t]*/\*(?:(?!\*/).)*\*/[ \t]*\n", "", text, flags=re.S)
    lines = (line.strip() for line in text.split("\n"))
    return "\n".join(line for line in lines
                     if line and not line.startswith("//")).encode("utf-8")


if __name__ == "__main__":
    with open(sys.argv[1], "rb") as f:
        sys.stdout.buffer.write(shrink(f.read()))
