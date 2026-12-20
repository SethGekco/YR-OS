#!/usr/bin/env python3
"""The texts tools/oracle/float_oracle.c converts (tools/oracle/run_float.sh).

Prints one job a line: A (atof), T (__strgtold12) and S 1 / S 3 (sscanf
"%f" and "%f,%f,%f") for every text, the text in hexadecimal. The texts:
hand-picked edge cases (signs, points, exponents, spaces, junk, the
limits of double and float, halfway cases, more digits than the parser
keeps) and seeded random decimals, short like the rules' and long.
"""
import random

FIXED = [
    '', ' ', '0', '1', '-1', '+1', '1.5', '.5', '5.', '.', '-', '+', '-.', '+.5',
    '  12', '\t3', '\n4', '\r5', '\v6', '\f7', ' \t\r\n 8', 'abc', '12abc', '1..5', '1.5.5',
    '--1', '+-1', '-+1', '1e5', '1E5', '1d5', '1D5', '1e', '1e+', '1e-', '1e+5', '1e-5',
    '1e05', '1e0', '1e-0', '1.e5', '.e5', 'e5', '0e5', '1e1e1', '1e+-1', '1 e5', '1e 5',
    '1+2', '1-2', '0-1', '00012', '000.000', '-0', '-0.0', '0.0000', '-0e9', '0e-99999',
    '1e5000', '1e5200', '1e5201', '1e-5000', '1e-5200', '1e-5201', '1e99999999999',
    '1e-99999999999', '1e308', '1.7976931348623157e308', '1.7976931348623158e308',
    '1.7976931348623159e308', '2e308', '4.9e-324', '5e-324', '2.4703282292062327e-324',
    '2.4703282292062328e-324', '3e-324', '1e-320', '2.2250738585072011e-308',
    '2.2250738585072014e-308', '2.225073858507201e-308', '0.1', '0.2', '0.3', '0.7',
    '1.1', '2.675', '3.14159265358979323846', '2.718281828459045235360287',
    '123456789012345678901234567890', '0.000000000000000000000000000001',
    '9007199254740993', '9007199254740995', '9007199254740992.5', '4503599627370497.5',
    '1.00000000000000011102230246251565404236316680908203125',
    '1.00000000000000011102230246251565404236316680908203124',
    '1.00000000000000011102230246251565404236316680908203126',
    '0x10', '0X1A', 'inf', 'INF', 'nan', 'infinity', '1,5', '1.5%', '50%', '-25%',
    '1.5,2.5,3.5', '1.5, 2.5 ,3.5', ' 1 , 2 , 3', '1;2;3', '1,2', '1,', ',1', '1,,2',
    '1.5e3x', '1,2,3,4', ' -1.5 ,+2e1, .5', '1,2 3', '7,x,9',
    '\xd9\xa1', '1\xb2', '\x80', '1.\xff', '\xa0' + '5',
    '99999999999999999999999999', '0.99999999999999999999999999',
    '999999999999999999999999', '9999999999999999999999999', '99999999999999999999999',
    '1234567890123456789012345', '12345678901234567890123456',
    '123456789012345678901234567', '0.1234567890123456789012345678',
    '1234567890123456789012344999', '1234567890123456789012345000',
    '1234567890123456789012345001', '1000000000000000000000000000000000001',
    '0.000000000000000000000000000000000000000000000001', '16777217', '16777216.5',
    '16777218.9999', '3.4028235e38', '3.4028236e38', '3.40282356e38', '3.40282357e38',
    '1e39', '1.4e-45', '1e-45', '7e-46', '7.1e-46', '1e-46', '1.17549435e-38',
    '1.1754942e-38', '0.05', '0.15', '0.25', '0.35', '0.45', '0.55', '0.65', '0.75',
    '0.85', '0.95', '1.25', '33.33', '66.666', '0.0001', '0.001', '0.01', '100.0',
    '1.0E-2', '2.5E+1', '0.5%', '100%', '1.5e', '1.5e+', '1.5e-x', '1e0005', '1e-0005',
    '.0', '0.', '-.0', '-0.', '+0', '1e-1', '9.999999999999999e22', '1e23', '8.589973e9',
    '5e-1', '0.30000000000000004', '0.1000000000000000055511151231257827',
    '123.456e-789', '123.456e789', '6.02214076e23', '1.602176634e-19',
]

def jobs(texts):
    for text in texts:
        h = text.encode('latin-1').hex() or '-'
        print('A', h)
        print('T', h)
        print('S 1', h)
        print('S 3', h)

def main():
    rng = random.Random(20261220)
    texts = list(FIXED)
    # Short decimals like the rules' (Speed=, Verses=, ROF multipliers).
    for _ in range(400):
        whole = rng.choice([0, 0, 0, 1, 2, 3, 5, 10, 25, 100, 1000])
        places = rng.randint(1, 4)
        texts.append('%d.%0*d' % (whole, places, rng.randrange(10 ** places)))
    # Long decimals with exponents: the last bit.
    for _ in range(700):
        digits = rng.randint(10, 30)
        mantissa = str(rng.randrange(1, 10)) + ''.join(str(rng.randrange(10)) for _ in range(digits - 1))
        point = rng.randint(0, digits)
        text = mantissa[:point] + '.' + mantissa[point:]
        exponent = rng.choice([None, rng.randint(-330, 310), rng.randint(-50, 40)])
        if exponent is not None:
            text += 'e%d' % exponent
        if rng.random() < 0.3:
            text = '-' + text
        texts.append(text)
    # Near float halfways: 17 significant digits around powers of two.
    for _ in range(200):
        value = rng.uniform(1, 2) * 2.0 ** rng.randint(-126, 127)
        texts.append('%.17g' % value)
    # Three numbers for "%f,%f,%f".
    for _ in range(100):
        parts = ['%.*f' % (rng.randint(0, 6), rng.uniform(-1000, 1000)) for _ in range(3)]
        texts.append(rng.choice([',', ', ', ' ,']).join(parts))
    # The power-of-ten tables' whole range (10^1 to 10^4096 and their
    # inverses, past the 12-byte number's own range): the 12-byte answers.
    for exponent in range(-5210, 5210, 23):
        digits = rng.randint(1, 27)
        mantissa = str(rng.randrange(1, 10)) + ''.join(str(rng.randrange(10)) for _ in range(digits - 1))
        texts.append('%s.%se%d' % (mantissa[:1], mantissa[1:], exponent))
    for exponent in (4096, 4932, 4933, 5199, 5200, 5201, -4096, -4931, -4951, -4952, -5199, -5200, -5201):
        texts.append('1e%d' % exponent)
        texts.append('9.99999999999999999999999e%d' % exponent)
    # Double denormals and the float's edges, densely.
    for exponent in list(range(-326, -300)) + list(range(-47, -36)) + list(range(36, 40)) + list(range(306, 310)):
        digits = rng.randint(1, 20)
        mantissa = str(rng.randrange(1, 10)) + ''.join(str(rng.randrange(10)) for _ in range(digits - 1))
        texts.append('%s.%se%d' % (mantissa[:1], mantissa[1:], exponent))
    jobs(texts)

main()
