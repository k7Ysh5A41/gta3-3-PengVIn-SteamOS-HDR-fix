"""Offline regression tests. No game, installed layers, X11 or DRM devices required."""
import io
import importlib.util
from pathlib import Path
import os
import tempfile
import unittest
from unittest.mock import patch

SPEC=importlib.util.spec_from_file_location("pv_r4",Path(__file__).resolve().parents[1]/"pv-r4.py")
GOOD=('card0-DP-1 connected enabled CRTC_ID=62 Colorspace=BT2020_RGB HDR_OUTPUT_METADATA=998 EOTF=2 (PQ) '
      'xy50000=34277,15430,13232,33398,7520,2881,15635,16455 maxMinCLLFALL=420,0,420,207')
REVERSED=GOOD.replace('Colorspace=BT2020_RGB ','')+' Colorspace=BT2020_RGB'
SDR='card0-DP-1 connected enabled Colorspace=Default HDR_OUTPUT_METADATA=0'
HDR={'DISPLAY_HDR_ENABLED':1,'app_hdr':1}

class TestHDR(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        h=Path(tmp.name)
        env=patch.dict(os.environ,{'HOME':str(h),'GAMESCOPE_WAYLAND_DISPLAY':'gamescope-0'},clear=True)
        env.start();self.addCleanup(env.stop)
        mod=self.m=importlib.util.module_from_spec(SPEC)
        SPEC.loader.exec_module(mod)
        mod.log=io.StringIO()
        self.status=h/'status';self.status.mkdir()
        self.native=h/'PV-Native.log'
        self.sleep=patch.object(mod.time,'sleep')
        self.sleep.start();self.addCleanup(self.sleep.stop)
    def control(self,*rows,x=HDR):
        with patch.object(self.m,'helper',side_effect=rows) as helper:
            c=self.m.Control(self.status,x)
            self.tries=helper.call_count
        return c
    def test_regular(self):
        c=self.control(GOOD)
        self.assertEqual(self.tries,1)
        self.assertTrue(c.matches)
        self.assertTrue((self.status/'panel-ok').is_file())
        self.assertEqual(c.env['VK_ADD_IMPLICIT_LAYER_PATH'],str(self.m.layer_dir))
        self.assertNotIn('VK_IMPLICIT_LAYER_PATH',c.env)
        self.assertEqual(c.env['PV_X71_SESSION'],str(self.status))
        self.assertNotIn('PV_X71_SESSION',os.environ)
        self.assertFalse((self.status/'pv-matrix').exists())
    def test_override(self):
        d=str(self.m.layer_dir)
        os.environ.update(VK_IMPLICIT_LAYER_PATH='/gamescope:'+d+':/steam',VK_ADD_IMPLICIT_LAYER_PATH='/extra')
        c=self.control(GOOD)
        self.assertEqual(c.env['VK_IMPLICIT_LAYER_PATH'],d+':/gamescope:/steam')
        self.assertEqual(c.env['VK_ADD_IMPLICIT_LAYER_PATH'],'/extra')
    def test_empty_override(self):
        os.environ.update(VK_IMPLICIT_LAYER_PATH='',VK_ADD_IMPLICIT_LAYER_PATH='/gamescope:/steam',PV_X71QN_SKIP='1')
        c=self.control(GOOD)
        self.assertNotIn('VK_IMPLICIT_LAYER_PATH',c.env)
        self.assertEqual(c.env['VK_ADD_IMPLICIT_LAYER_PATH'],str(self.m.layer_dir)+':/gamescope:/steam')
        self.assertEqual(c.env['PV_X71QN_SKIP'],'1')
    def test_transient(self):
        c=self.control('',SDR,REVERSED)
        self.assertEqual(self.tries,3)
        self.assertTrue(c.matches)
        self.assertTrue((self.status/'panel-ok').is_file())
    def test_no_game(self):
        os.environ.clear()
        c=self.control(GOOD)
        self.assertFalse(c.matches)
        self.assertNotIn('PV_X71QN_HDR',c.env)
    def test_no_sdr_retry(self):
        c=self.control(SDR,x={'DISPLAY_HDR_ENABLED':0})
        self.assertEqual(self.tries,1)
        self.assertFalse(c.matches)
    def test_reject(self):
        for row in [SDR,'',GOOD.replace('34277','35400'),GOOD.replace('DP-1','DP-2'),
                    GOOD+'\n'+GOOD.replace('card0','card1'),GOOD.replace('BT2020_RGB','BT2020_RGBX'),
                    GOOD.replace('EOTF=2','EOTF=0'),GOOD.replace('enabled','disabled')]:
            with self.subTest(row=row):
                c=self.control(*[row]*4)
                self.assertEqual(self.tries,4)
                self.assertFalse(c.matches)
                self.assertFalse((self.status/'panel-ok').exists())
                self.assertNotIn('PV_X71QN_HDR',c.env)
                self.assertEqual((self.status/'pv-matrix').read_text(),'2')
    def test_post_start(self):
        c=self.control(GOOD)
        for row,enabled in [(SDR,False),(GOOD.replace('card0','card1'),False),(REVERSED,True),('',False)]:
            with patch.object(self.m,'helper',return_value=row):
                c.record('transition',HDR,True)
            self.assertEqual((self.status/'panel-ok').is_file(),enabled)
    def test_matrix(self):
        c=self.control(GOOD)
        for line,state in [('Vulkan instance',-1),('gpu=1002:73a5 eligible=1',-1),
            ('swapchain 2560x1440 cs=1000104008 format=64 candidate=1 usage=13',2),
            ('matrix ON X71QN PQ submitted',1),('matrix OFF (original)',0),('present error -1',2)]:
            with (self.status/'matrix.log').open('a') as f:f.write(line+'\n')
            c.read_layer()
            self.assertEqual((self.status/'pv-matrix').read_text(),str(state))
    def test_unknown(self):
        c=self.control(GOOD)
        self.m.replace(self.status/'pv-output',1)
        c.layer_deadline=1;c.next_check=float('inf')
        c.tick(True)
        self.assertIn('no Vulkan layer session seen yet',self.m.log.getvalue())
        self.assertFalse((self.status/'pv-matrix').exists())
    def test_output(self):
        reader=self.m.Reader(self.status)
        for line,expected in [('hdr=2',-1),('HDR mode: enabled (the display offers HDR10)',-1),
                     ('HDR10 swapchain metadata unavailable; continuing without VK_EXT_hdr_metadata',-1),
                     ('HDR10 swapchain metadata set through AMD\'s swapchain',1),
                     ('title swapchain recreated color_space=0',0),
                     ('title swapchain recreated \x1b[3mcolor_space\x1b[0m\x1b[2m=\x1b[0m1000104008',1),
                     ('title swapchain recreated color_space=77',-1)]:
            reader.feed(line)
            self.assertEqual(reader.status.read_text(),str(expected))
        self.assertFalse((self.status/'pv-matrix').exists())
    def test_bind_current_log_and_restart(self):
        reader=self.m.Reader(self.status)
        reader.folder.mkdir(parents=True)
        for run,cs,expected in [('20261222-144919-12121',1000104008,1),('20261222-144919-012121',0,0)]:
            src=reader.folder/(run+'.log')
            src.write_text('title swapchain recreated color_space=%d\n'%cs)
            (reader.folder/'unrelated.log').write_text('title swapchain recreated color_space=77\n')
            with self.native.open('a') as f:f.write('run '+run+', log '+str(src)+'\n')
            reader.poll()
            self.assertEqual(reader.source,src)
            self.assertEqual(reader.status.read_text(),str(expected))
    def test_native_fallback(self):
        r=self.m.Reader(self.status)
        self.native.write_text('title swapchain recreated color_space=0\n')
        r.oldtime=self.native.stat().st_mtime_ns
        r.poll()
        self.assertEqual(r.status.read_text(),'-1')
        r.oldtime=-1
        self.native.write_text('run 20261222-144919-12121, log /somewhere/else.log\ntitle swapchain recreated color_space=1000104008\n')
        r.poll()
        self.assertIsNone(r.source)
        self.assertEqual(r.status.read_text(),'1')

if __name__=='__main__':unittest.main()
