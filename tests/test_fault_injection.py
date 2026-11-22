"""pytest front end for A9.  Hardware:  pytest tests -v --port COM5
Without --port the tests run against the fake bus (harness check only)."""
import pytest
import fi_core

@pytest.mark.parametrize("scenario", fi_core.SCENARIOS, ids=lambda f: f.__name__)
def test_scenario(scenario, target, collect):
    r = scenario(target)
    collect.append(r)
    assert r.passed, f"{r.name} ({r.req}): {r.detail}"
