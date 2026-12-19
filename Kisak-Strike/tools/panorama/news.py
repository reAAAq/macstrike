"""Restore the last pre-CS2 feature headlines from Steam's public announcements."""
import argparse
import json
import re
from datetime import datetime
from pathlib import Path
from urllib.request import urlopen
from zoneinfo import ZoneInfo

from build_runtime import script

ENDPOINT = ("https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/"
            "?appid=730&feeds=steam_community_announcements&count=25&enddate=1695686400")
HEADLINES = {"5141476355659151610", "5124585319849773926"}


def snapshot(response):
    items = []
    for post in response["appnews"]["newsitems"]:
        if post["gid"] not in HEADLINES or post["appid"] != 730:
            continue
        date = datetime.fromtimestamp(post["date"], ZoneInfo("America/Los_Angeles"))
        items.append(dict(title=post["title"], date=date.strftime("%Y-%m-%d"), categories=[],
                          description=re.sub(r"\[.*?\]", "", post["contents"]).split("\n")[0],
                          link="https://store.steampowered.com/news/app/730/view/" + post["gid"]))
    if {item["date"] for item in items} != {"2023-08-31", "2023-08-03"}:
        raise ValueError("Unexpected 2023 announcement set")
    return {"items": items}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with urlopen(ENDPOINT, timeout=15) as response:
        feed = snapshot(json.load(response))
    script(args.output, "news.js", "PanoramaNews", feed)
