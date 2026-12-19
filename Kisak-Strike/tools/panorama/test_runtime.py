"""Verify locally staged source, level data and bone tracks without launching Steam."""
import base64
import json
import os
from pathlib import Path
import re
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile

import numpy as np

from build_runtime import build, game_modes
from news import snapshot


class DataTests(unittest.TestCase):
    def test_game_modes(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'gamemodes.txt').write_text('"GameModes.txt" { // map list\n'
                                               '"mapgroups" { "mg_a" {"maps" {"a" ""}} }}')
            self.assertEqual(game_modes(root)['mapgroups']['mg_a']['maps'], {'a': ''})

    def test_missing_news_is_not_replaced_by_newer_headlines(self):
        with self.assertRaises(ValueError):
            snapshot({"appnews": {"newsitems": [{"gid": "1", "title": "New release"}]}})


@unittest.skipUnless(os.environ.get('CSGO_DIR'), 'Set CSGO_DIR to test the installed Legacy files')
class SourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.game = Path(os.environ['CSGO_DIR'])
        tmp = TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.root = Path(tmp.name)
        build(cls.game, cls.root)
        cls.assets = cls.read('assets')

    @classmethod
    def read(cls, name):
        script = (cls.root / (name + '.js')).read_text()
        return json.loads(script.split('=', 1)[1].removesuffix(';\n'))

    def model(self, name):
        text = (self.root / 'models' / (name + '.js')).read_text()
        self.assertTrue(text.startswith('Preview.register("' + name + '",'))
        return json.loads(text.split(',', 1)[1].removesuffix(');\n'))

    def test_sources(self):
        files = self.read('sources')
        with ZipFile(self.game / 'panorama/code.pbin') as archive:
            for filename in archive.namelist():
                key = filename.replace('\\', '/').removeprefix('panorama/')
                if key.endswith(('.xml', '.css', '.js')):
                    self.assertEqual(files[key], archive.read(filename).decode('utf-8-sig'), key)
        for page in ('mainmenu', 'mainmenu_play', 'teamselectmenu', 'buymenu', 'loadingscreen'):
            self.assertIn('scripts/' + page + '.js', files)
            for path in re.findall(r'<include\s+src="file://\{resources\}/([^"]+)"',
                                   files['layout/' + page + '.xml']):
                self.assertIn(path, files)

    def test_local_major_history(self):
        events = self.read("tournaments")
        self.assertEqual(len(events), 19)
        for event, teams in events.items():
            self.assertEqual(len(teams), 8, event)
            self.assertEqual(len(teams[0]["players"]), 5, event)
            for team in teams:
                self.assertIn("tournaments/teams/" + team["tag"].lower() + ".svg", self.assets["images"])
        champion = events["21"][0]
        self.assertEqual(champion["tag"], "VITA")
        self.assertIn("ZywOo", [p["name"] for p in champion["players"].values()])
        for player in champion["players"].values():
            self.assertIn("tournaments/avatars/21/" + player["accountid64"] + ".png", self.assets["images"])

    def test_level_overviews(self):
        for level in self.assets['maps']:
            if not (self.game / 'resource/overviews' / (level + '_radar.dds')).is_file():
                continue
            self.assertIn(level, self.assets['overviews'])
            key = 'file://{images_overviews}/' + level + '_radar.dds'
            self.assertTrue((self.root / self.assets['images'][key]).is_file())

    def test_weighted_tracks(self):
        tracks = self.assets['models']['tracks']
        for side in ['ct', 't']:
            for clip in ['idle', 'confirm', 'rifle', 'buy-aug']:
                self.assertIn(side + '-' + clip, tracks)
        bones = {}
        for key, actors in tracks.items():
            track = self.model(key)
            self.assertEqual(set(track['frames']), set(actors))
            self.assertGreater(track['count'], 0)
            self.assertGreater(track['fps'], 0)
            for actor in actors:
                if actor not in bones:
                    mesh = self.model(actor)
                    vertices = np.frombuffer(base64.b64decode(mesh['vertices']), '<f4').reshape(-1, 12)
                    self.assertTrue(np.isfinite(vertices).all())
                    self.assertGreater(len(vertices), 0)
                    bones[actor] = mesh['bones']
                matrices = np.frombuffer(base64.b64decode(track['frames'][actor]), '<f4')
                matrices = matrices.reshape(track['count'], bones[actor], 3, 4)
                self.assertTrue(np.isfinite(matrices).all(), key)
                if actor == actors[0] and '-buy-' not in key:
                    self.assertGreater(len(matrices), 1)
                    self.assertFalse(np.array_equal(matrices[0], matrices[1]), key)


if __name__ == '__main__':
    unittest.main()
