import os, sys
import pytest
sys.path.insert(0, os.path.dirname(__file__))
import fi_core

def pytest_addoption(parser):
    parser.addoption("--port", default=None, help="Blue Pill gateway COM port (hardware run)")
    parser.addoption("--baud", type=int, default=115200)

_results = []
_mode = {"v": "FAKE harness (no hardware)"}

@pytest.fixture(scope="session")
def target(request):
    port = request.config.getoption("--port")
    prof = fi_core.load_profile()
    if port:
        bus = fi_core.RealBus(port, request.config.getoption("--baud")); _mode["v"] = f"HARDWARE {port}"
    else:
        bus = fi_core.FakeBus(prof)
    yield fi_core.Target(bus, profile=prof)
    bus.close()

@pytest.fixture(scope="session")
def collect():
    return _results

def pytest_sessionfinish(session, exitstatus):
    if _results:
        fi_core.write_reports(_results, _mode["v"])
