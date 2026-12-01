"""Install selection and DLL preservation regressions, using temporary folders only."""
from __future__ import annotations

import json
import os
import subprocess
import tempfile
import unittest
from contextlib import ExitStack
from pathlib import Path
from unittest import mock

from riftstone import ddo, package
from riftstone.errors import RiftError
from riftstone.game import Game, find_game
from riftstone.studio import Studio


class InstallSelection(unittest.TestCase):
    def setUp(self):
        stack = self.enterContext(ExitStack())
        self.root = Path(stack.enter_context(tempfile.TemporaryDirectory()))
        stack.enter_context(mock.patch.dict(os.environ, {
            'RIFTSTONE_LAUNCH_DIR': '', 'RIFTSTONE_GAME': '', 'RIFTSTONE_DDO_ASSETS': ''}))
        self.default = self.game('steam/steamapps/common/DDDA', 'ddda')
        self.offline = self.game('offline copy', 'ddda')
        self.online = self.game('online', 'ddo')
        stack.enter_context(mock.patch('riftstone.game._steam_libraries', return_value=[self.root/'steam']))
        self.ddos = stack.enter_context(mock.patch('riftstone.game._ddo_candidates', return_value=[self.online]))
        stack.enter_context(mock.patch('riftstone.game.Path.cwd', return_value=self.root))

    def game(self, name, kind):
        folder = self.root/name
        (folder/'nativePC/rom').mkdir(parents=True)
        (folder/(kind.upper()+'.exe')).write_bytes(b'fixture')
        return folder

    def test_nonsteam_in_game_and_nested_launcher(self):
        for d in (self.offline, self.offline/'riftstone'):
            with mock.patch.dict(os.environ, {'RIFTSTONE_LAUNCH_DIR':str(d)}):
                self.assertEqual(find_game().root, self.offline)
                self.assertEqual(find_game('ddo').root, self.online)
                self.assertEqual(find_game(self.default).root, self.default)

    def test_explicit_executable_and_env_have_priority(self):
        with mock.patch.dict(os.environ, {'RIFTSTONE_GAME':str(self.online/'DDO.exe'),
                                        'RIFTSTONE_LAUNCH_DIR':str(self.offline)}):
            self.assertEqual(find_game().root, self.online)
            self.assertEqual(find_game('ddda').root, self.offline)
            with self.assertRaises(RiftError):
                find_game(self.root/'missing')

    def test_keyword_cannot_select_wrong_game(self):
        self.ddos.return_value=[self.offline]
        with self.assertRaises(RiftError):
            find_game('ddo')

    def test_mixed_client_requires_specific_executable(self):
        (self.online/'DDDA.exe').touch()
        with self.assertRaisesRegex(RiftError,'Both game'):
            find_game(self.online)
        self.assertEqual(find_game(self.online/'DDO.exe').kind,'ddo')

    def test_server_only_or_incomplete_client_cannot_fall_back_to_steam(self):
        for marker in ('Arrowgene.Ddon.config.json','DDO.exe','EnemySpawn.json'):
            p=self.root/marker
            p.touch()
            with self.assertRaisesRegex(RiftError,'complete client'):
                find_game()
            p.unlink()

    def test_relative_arrowgene_asset_path_uses_configuration_directory(self):
        server=self.root/'server'
        assets=server/'Files/Assets'
        assets.mkdir(parents=True)
        (assets/'EnemySpawn.json').write_text('[]')
        (server/'Arrowgene.Ddon.config.json').write_text(json.dumps({'AssetPath':'Files/Assets'}))
        self.assertEqual(ddo.need_assets(Game(self.online,'ddo')), assets)
        with mock.patch.dict(os.environ,{'RIFTSTONE_DDO_ASSETS':str(self.offline)}):
            with self.assertRaisesRegex(RiftError,'EnemySpawn.json'):
                ddo.need_assets(Game(self.online,'ddo'))

    def test_studio_round_trip_keeps_selected_copy(self):
        studio=Studio(find_game(self.offline),self.root/'workspace')
        with mock.patch.object(studio,'start_index'):
            studio.switch('ddo')
            self.assertEqual(studio.game.root,self.online)
            studio.switch('ddda')
            self.assertEqual(studio.game.root,self.offline)

    @unittest.skipUnless(os.name=='nt','Windows batch launcher')
    def test_player_protects_existing_backup_and_check_is_read_only(self):
        here=self.offline/package.START_HERE
        here.write_bytes(package._start_here([]))
        plugins=self.offline/'riftstone/plugins'
        (plugins/'off').mkdir(parents=True)
        (plugins/'enemy_cap.asi').write_bytes(b'old')
        (plugins/'off/enemy_cap.asi').write_bytes(b'new')
        spare=self.offline/'riftstone/loader/dinput8.dll'
        spare.parent.mkdir()
        spare.write_bytes(b'MZ RiftstoneLoaderVersion')
        chain=self.offline/'dinput8_chain.dll'
        chain.write_bytes(spare.read_bytes())
        backup=self.offline/'dinput8_chain.dll.riftstone-old'
        backup.write_bytes(b'previous chain')
        def run(action):
            return subprocess.run(['cmd','/d','/c',str(here),action],cwd=self.root,
                                  capture_output=True,text=True,timeout=30,
                                  creationflags=subprocess.CREATE_NO_WINDOW)
        self.assertIn(str(self.offline).casefold(),run('check').stdout.casefold())
        self.assertEqual((plugins/'enemy_cap.asi').read_bytes(),b'old')
        result=run('fix')
        self.assertEqual(result.returncode,6,result.stdout)
        self.assertEqual(backup.read_bytes(),b'previous chain')
        self.assertTrue(chain.is_file())
