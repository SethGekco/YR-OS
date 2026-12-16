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
        self.assertEqual(parse('not built')['status'],'other')
        self.assertEqual(parse('built: now')['status'],'built')
if __name__=='__main__': unittest.main()
