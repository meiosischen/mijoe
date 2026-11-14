#!/usr/bin/env python3
"""Exercise both native mouse requests and terminal right-button reports."""
import importlib.util
import json
import os
from pathlib import Path
import select
import subprocess
import time
import unittest

spec=importlib.util.spec_from_file_location('bridge',Path(__file__).with_name('macos_gui_bridge_test.py'))
bridge=importlib.util.module_from_spec(spec);spec.loader.exec_module(bridge)

class ContextMenuTests(unittest.TestCase):
    options=()
    setUp=bridge.BridgeTests.setUp
    tearDown=bridge.BridgeTests.tearDown
    packet=bridge.BridgeTests.packet
    call=bridge.BridgeTests.call
    wait_exit=bridge.BridgeTests.wait_exit

    def receive(self, identifier):
        deadline=time.monotonic()+5
        while time.monotonic()<deadline:
            while b'\n' in self.buffer:
                line,_,tail=self.buffer.partition(b'\n');self.buffer=bytearray(tail)
                response=json.loads(line)
                if 'clipboardText' in response:self.clipboard=response['clipboardText']
                if response['id']==identifier:return response
            ready,_,_=select.select([self.response,self.editor.fd],[],[],0.05)
            if self.editor.fd in ready:self.editor.drain(0.01)
            if self.response in ready:self.buffer.extend(os.read(self.response,65536))
        raise AssertionError('Missing response: '+repr(bytes(self.editor.output)[-800:]))

    def state(self, keys=''):
        if keys:self.editor.send(keys)
        return self.call(1)

    def right(self,terminal=False):
        if terminal:
            self.editor.send('\x1b[<2;8;5M\x1b[<2;8;5m')
            return self.state()
        return self.call(14,'5;7;4')

    def open(self,data):
        self.open_number=getattr(self,'open_number',0)+1
        path=self.directory/f'input-{self.open_number}.txt';path.write_bytes(data)
        self.editor.ex('e '+str(path));return path

    def select(self,text):
        self.editor.send('gg0v'+(str(len(text)-1)+'l' if len(text)>1 else ''))

    def test_order_and_preserve_selection_both_frontends(self):
        for terminal in (False,True):
            with self.subTest(terminal=terminal):
                self.editor.send('\x1bgg0v2l')
                before=self.call(4)['text']
                r=self.right(terminal);self.assertTrue(r['contextActive']);self.assertEqual(r['contextCount'],6)
                self.assertEqual(r['contextSelected'],0)
                r=self.state('\r');self.assertFalse(r['contextActive']);self.assertEqual(self.clipboard,before)
                self.assertEqual(self.call(4)['text'],before)

    def test_grep_literal_quotes_spaces_regex_pipes_and_option_prefix(self):
        terms=['a "quote" and \'single\' \\ path | [x].* $HOME', '-f -- 中文 spaced phrase', ':123']
        for text in terms:
            with self.subTest(text=text):
                self.editor.send('\x1b')
                self.open((text+'\nother\n'+text+'\n').encode())
                self.select(text);self.right()
                r=self.state('j\r')
                self.assertTrue(r['grepActive'],r);self.assertEqual(r['grepCount'],2)
                self.assertFalse(r['changed']);self.state('\x1b')

    def test_set_highlight_is_one_literal(self):
        text=':123 "two words" \\ [x].* | tail'
        self.open((text+'\n'+text+'\n').encode());self.select(text)
        self.right(True);r=self.state('jj\r')
        self.assertEqual(r['contextKind'],4);self.assertEqual(r['contextCount'],16)
        r=self.state('\r')
        self.assertEqual(r['temporaryHighlights'],1);self.assertFalse(r['changed'])

    def test_color_picker_cancel_and_two_clear_actions(self):
        self.open(b'alpha beta\nalpha beta\n');self.select('alpha')
        self.right();r=self.state('jj\r');self.assertEqual(r['contextCount'],16)
        r=self.state('\x1b');self.assertEqual(r['temporaryHighlights'],0)
        self.right();r=self.state('jj\rj\r');self.assertEqual(r['temporaryHighlights'],1)
        self.state('\x1b:set-hl #123456 beta\rgg0v4l')
        self.right();r=self.state('jjj\r');self.assertEqual(r['temporaryHighlights'],1)
        self.right();r=self.state('jjjj\r');self.assertEqual(r['temporaryHighlights'],0)

    def test_directory_path_opens_shared_picker(self):
        folder=self.directory/'目录 with spaces';folder.mkdir()
        (folder/'editable.rs').write_text('fn main() {}\n')
        (folder/'nested').mkdir()
        self.editor.ex('e '+str(folder))
        r=self.state();self.assertEqual(r['contextKind'],2);self.assertEqual(r['contextCount'],1)
        r=self.state('\r');self.assertEqual(r['file'],str(folder/'editable.rs'))
        self.assertFalse(r['changed'])
        empty=folder/'nested'
        self.editor.ex('e '+str(empty));r=self.state()
        self.assertEqual(r['contextCount'],0)
        r=self.state('\x1b');self.assertEqual(r['file'],str(folder/'editable.rs'))

    def test_buffer_picker_order_disabled_and_split_activation(self):
        r=self.state();self.assertEqual((r['bufferRank'],r['bufferCount']),(1,1))
        self.right();r=self.state('G\r');self.assertEqual(r['contextKind'],1)
        self.state('\x1b')
        first=self.editor.path
        second=self.open(b'second\n')
        r=self.state();self.assertEqual((r['bufferRank'],r['bufferCount']),(2,2))
        self.right();r=self.state('G\r');self.assertEqual(r['contextKind'],5)
        r=self.state('g\r');self.assertEqual(r['file'],str(first));self.assertEqual(r['bufferRank'],1)
        self.editor.send('\x0bO')
        self.editor.ex('e '+str(second));row=self.state()['pathRow']
        self.right();self.state('G\r');r=self.state('g\r')
        self.assertEqual(r['file'],str(first));self.assertNotEqual(r['pathRow'],row)
        self.right();self.state('G\r');r=self.state('G\r')
        self.assertEqual(r['file'],str(second));self.assertEqual(r['pathRow'],row)
        self.assertEqual(r['bufferCount'],2)

    def test_no_selection_menu_always_has_two_final_items(self):
        r=self.right();self.assertEqual(r['contextCount'],3)
        self.assertFalse(self.state('\x1b')['contextActive'])

    def test_pasted_commands_cannot_activate_context_actions(self):
        self.right()
        r=self.state('\x1b[200~j\r:q!\r\x1b[201~')
        self.assertTrue(r['contextActive']);self.assertEqual(r['contextKind'],1)
        self.assertEqual(r['contextSelected'],0);self.assertFalse(r['changed'])
        self.state('\x1b')

    def test_picker_all_files_hidden_binary_special_names_and_scrolling(self):
        for n in range(75):(self.directory/f'{n:03d}.bin').write_bytes(b'\0\xff\x01')
        special=self.directory/'000 spaces \' " \\ 中文\nname.bin';special.write_bytes(b'\0\xffbinary')
        (self.directory/'.hidden').write_text('hidden')
        r=self.right();self.assertEqual(r['contextCount'],3)
        r=self.state('\r');self.assertEqual(r['contextKind'],2);self.assertEqual(r['contextCount'],78)
        r=self.state('\x1b[6~');self.assertGreater(r['contextTop'],0)
        r=self.call(15,'-3');self.assertTrue(r['ok'])
        r=self.state('gj\r');self.assertFalse(r['contextActive'])
        self.assertEqual(r['fullPath'],str(special));self.assertTrue(r['hex']);self.assertFalse(r['changed'])

    def target_picker(self):
        target=self.directory/'000-target.txt';target.write_bytes(b'target\n')
        self.right();self.state('\r')
        return target,self.state('g\r')

    def test_dirty_cancel_save_and_keep_buffer(self):
        self.editor.send('iX\x1b')
        target,r=self.target_picker();self.assertEqual(r['contextKind'],3)
        r=self.state('\r');self.assertFalse(r['contextActive']);self.assertTrue(r['changed'])
        self.assertEqual(r['file'],str(self.editor.path))
        _,r=self.target_picker();r=self.state('g\r')
        self.assertEqual(r['file'],str(target));self.assertEqual(self.editor.path.read_bytes(),b'Xabcdef\n')
        self.editor.ex('e '+str(self.editor.path));self.editor.send('iY\x1b')
        _,r=self.target_picker();r=self.state('k\r')
        self.assertEqual(r['file'],str(target));self.assertEqual(r['dirtyBuffers'],1)
        self.editor.ex('bp');self.assertTrue(self.state()['changed'])

    def test_switch_keeps_default_large_threshold(self):
        target=self.directory/'000-large.txt';target.write_bytes(b'line\n'*250000)
        self.editor.ex('set nowrap')
        self.right();self.state('\r');r=self.state('g\r')
        # Default threshold is intentionally unchanged, so this small file opens normally.
        self.assertEqual(r['file'],str(target));self.assertFalse(r['largePending'])

    def test_unnamed_save_prompt_before_switch_and_disabled_reveal(self):
        self.editor.ex('enew');self.editor.send('iunsaved\x1b')
        r=self.right();self.assertEqual(r['contextCount'],3)
        r=self.state('j\r');self.assertTrue(r['contextActive'])
        self.state('\x1b')
        target,r=self.target_picker();self.assertEqual(r['contextKind'],3)
        self.editor.send('g\r')
        self.assertIn(b'Name of file to save',self.editor.output)
        destination=self.directory/'saved unnamed.txt'
        self.editor.send(str(destination)+'\r')
        r=self.state();self.assertEqual(Path(r['file']).resolve(),target.resolve());self.assertEqual(destination.read_bytes(),b'unsaved')

    def test_mouse_clicks_activate_menu_and_picker(self):
        target=self.directory/'000.bin';target.write_bytes(b'\0\xff')
        self.right()
        # Menu anchor (7,4): the first item is row 5 in zero-based cells.
        r=self.call(14,'1;9;5');self.assertEqual(r['contextKind'],2)
        self.call(14,'3;9;5')
        # 140x40 screen -> picker at (14,5), first row y=6.
        r=self.call(14,'1;16;6');self.assertFalse(r['contextActive'])
        self.assertEqual(r['file'],str(target));self.assertTrue(r['hex'])

class LowThresholdTests(unittest.TestCase):
    options=('-large_threshold','1')
    setUp=ContextMenuTests.setUp
    tearDown=ContextMenuTests.tearDown
    packet=ContextMenuTests.packet
    call=ContextMenuTests.call
    wait_exit=ContextMenuTests.wait_exit
    receive=ContextMenuTests.receive
    state=ContextMenuTests.state
    right=ContextMenuTests.right
    def test_switch_preserves_large_prompt(self):
        target=self.directory/'000-large.txt';target.write_bytes(b'line\n'*250000)
        self.right();self.state('\r');r=self.state('g\r')
        self.assertEqual(r['file'],str(target));self.assertTrue(r['largePending'])
        self.assertLessEqual(r['readBytes'],65536)
        r=self.call(17,'lazy');self.assertTrue(r['readonly']);self.assertTrue(r['lazy'])

class TerminalOnlyTests(unittest.TestCase):
    def test_right_menu_in_traditional_console_mode(self):
        import tempfile
        original=subprocess.check_output(['/usr/bin/pbpaste'])
        with tempfile.TemporaryDirectory() as directory:
            editor=bridge.pty_tests.Editor(Path(directory),b'abcdef\n',options=('-novim','-mouse'))
            try:
                editor.send('\x1b[<0;1;2M\x1b[<32;4;2M\x1b[<0;4;2m')
                editor.send('\x1b[<2;8;5M\x1b[<2;8;5m')
                editor.send('\r')
                self.assertEqual(subprocess.check_output(['/usr/bin/pbpaste']),b'abc')
                editor.send('\x0b\x18')  # Traditional JOE save-and-exit; drain before reaping.
                deadline=time.monotonic()+5
                while editor.status is None and time.monotonic()<deadline:
                    editor.drain(0.05)
                    pid,status=os.waitpid(editor.pid,os.WNOHANG)
                    if pid:editor.status=status
                self.assertEqual(editor.status,0)
            finally:
                editor.close()
                subprocess.run(['/usr/bin/pbcopy'],input=original,check=True)

    def test_right_click_copies_to_system_clipboard_without_gui_pipe(self):
        import tempfile
        original=subprocess.check_output(['/usr/bin/pbpaste'])
        with tempfile.TemporaryDirectory() as directory:
            editor=bridge.pty_tests.Editor(Path(directory),b'copy "quoted" \\ value\n')
            try:
                self.assertIn(b'\x1b[?1006h',editor.output)
                editor.send('v19l')
                editor.send('\x1b[<2;8;5M\x1b[<2;8;5m')
                editor.send('\r')
                self.assertEqual(subprocess.check_output(['/usr/bin/pbpaste']),b'copy "quoted" \\ valu')
                self.assertEqual(editor.finish(save=False),b'copy "quoted" \\ value\n')
            finally:
                editor.close()
                subprocess.run(['/usr/bin/pbcopy'],input=original,check=True)

if __name__=='__main__':unittest.main(verbosity=2)
