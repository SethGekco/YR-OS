import unittest
from evidence import outcomes, features, inventory
from pathlib import Path
from tempfile import TemporaryDirectory
class Audit(unittest.TestCase):
    def test_partial(self):
        self.assertFalse(outcomes('1/2 Testing: a\nTest Passed.\nEnd testing: today')[2])
    def test_aborted(self):
        self.assertFalse(outcomes('1/1 Testing: a\nTest Passed.')[2])
    def test_out_of_order(self):
        tests,n,full=outcomes('2/2 Testing: b\nTest Failed.\n1/2 Testing: a\nTest Passed.\nEnd testing: today')
        self.assertEqual((tests,n,full),({'a':'Passed','b':'Failed'},2,True))
    def test_duplicate(self):
        self.assertFalse(outcomes('1/2 Testing: a\nTest Passed.\n1/2 Testing: a\nTest Passed.\nEnd testing: today')[2])
    def test_state(self):
        def parse(state):
            return list(features(['### Example','| Change | Kind | State |','|---|---|---|',f'| A | B | {state} |']))[0]
        self.assertEqual(parse('open: pending')['id'],parse('built: now')['id'])
        self.assertEqual(parse('not built')['status'],'not built')
        self.assertEqual(parse('built: now')['status'],'built')
    def test_number_is_not_heading(self):
        lines=['### Alpha 7 (CE)','#0030 is a build number','| Change | Kind | State |','|---|---|---|','| X | Y | left as is |']
        row=list(features(lines))[0]
        self.assertEqual((row['series'],row['status']),('Alpha 7 (CE)','left as'))
    def test_unknown(self):
        lines=['### Sample','| Change | Kind | State |','|---|---|---|',"| X | Y | can't test: no case |"]
        self.assertEqual(list(features(lines))[0]['status'],"can't test")
    def test_duplicate_claim(self):
        lines=['### Sample','| Change | Kind | State |','|---|---|---|','| X | Y | open |','| X | Y | built |']
        with self.assertRaises(ValueError): list(features(lines))
    def test_output_does_not_override_result(self):
        log = ('1/1 Testing: a\nOutput:\nTest Passed.\n2/2 Testing: b\n'
               '<end of output>\nTest Failed.\nEnd testing: today')
        self.assertEqual(outcomes(log), ({'a':'Failed'},1,True))

    def test_mixed_totals(self):
        self.assertFalse(outcomes('1/1 Testing: a\nTest Passed.\n2/2 Testing: b\nTest Passed.\nEnd testing: today')[2])

    def test_repeated_index(self):
        self.assertFalse(outcomes('1/2 Testing: a\nTest Passed.\n1/2 Testing: b\nTest Passed.\nEnd testing: today')[2])

    def test_orphan_result(self):
        self.assertFalse(outcomes('1/1 Testing: a\nTest Passed.\nTest Failed.\nEnd testing: today')[2])

    def test_inventory(self):
        with TemporaryDirectory() as tmp:
            build = Path(tmp)/'build-win32'
            d = build/'tests'
            d.mkdir(parents=True)
            (d/'CTestTestfile.cmake').write_text('add_test([=[a_test]=] "a_test.exe")\nadd_test([=[b_test]=] "b_test.exe")')
            (d/'a_test.exe').write_bytes(b'example')
            (d/'b_test.exe').touch()
            result = inventory(build, {'a_test','c_test'}, {'a_test':'Passed'})
            self.assertTrue(result['manifest_readable'])
            self.assertEqual(result['absent_binaries'], ['b_test'])
            self.assertEqual(result['unreported'], ['b_test'])
            self.assertEqual(result['obsolete'], ['b_test'])
            self.assertEqual(result['unregistered'], ['c_test'])

    def test_missing_manifest(self):
        with TemporaryDirectory() as tmp:
            self.assertFalse(inventory(Path(tmp), set(), {})['manifest_readable'])
if __name__=='__main__': unittest.main()
