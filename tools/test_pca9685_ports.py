"""Legacy entry point for the actual-source PCA9685 port regression.

All 16 channels, catalog values and digital/analog publication order are
covered by portMatrixTest in the full settings and runtime fixture.
"""
from test_pca9685_settings import ROOT, common, checks, run

if __name__ == '__main__':
    for mqtt in (True, False):
        run(ROOT / 'src/module/pca9685_.h', ROOT / 'data/pages_base/pca9685.json',
            common, checks, mqtt)
