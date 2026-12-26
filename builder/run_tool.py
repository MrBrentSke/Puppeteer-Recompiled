"""Runs one of the lifter's scripts with python -I, which leaves the script's own folder out of the search path."""
import os, runpy, sys
sys.argv = sys.argv[1:]; sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0])))
if __name__ == '__main__': runpy.run_path(sys.argv[0], run_name='__main__')
