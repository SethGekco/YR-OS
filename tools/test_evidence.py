import unittest
from evidence import outcomes,features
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
if __name__=='__main__': unittest.main()
