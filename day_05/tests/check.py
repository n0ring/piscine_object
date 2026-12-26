import os
import re
import subprocess
import sys
import tempfile
import uuid
from contextlib import contextmanager
from pathlib import Path


PROGRAM = Path(sys.argv[1]).resolve()
ROOT = Path(__file__).resolve().parents[1]


@contextmanager
def test_directory():
    directory = Path(tempfile.gettempdir()) / ("train-test-" + uuid.uuid4().hex)
    directory.mkdir()
    try:
        yield directory
    finally:
        for file in directory.iterdir():
            file.unlink()
        directory.rmdir()


def run(directory, *args, seed="42"):
    return subprocess.run(
        [str(PROGRAM), *map(str, args)],
        cwd=directory,
        env={**os.environ, "TRAIN_SEED": seed},
        text=True,
        capture_output=True,
        timeout=15,
    )


def scenario(directory, network, trains, seed="42"):
    (directory / "network.txt").write_text(network, encoding="ascii")
    (directory / "trains.txt").write_text(trains, encoding="ascii")
    return run(directory, "network.txt", "trains.txt", seed=seed)


def minutes(time):
    hours, mins = time.rstrip("m").split("h")
    return int(hours) * 60 + int(mins)


def result(directory, name, departure, distance=None):
    lines = (directory / f"{name}_{departure}.result").read_text().splitlines()
    assert lines[0] == f"Train : {name}", lines[0]
    prefix = "Final travel time : "
    assert lines[1].startswith(prefix), lines[1]
    elapsed = minutes(lines[1][len(prefix):])
    assert len(lines) > 3
    assert "[0.00km] - [Stopped]" in lines[-1], lines[-1]
    times = []
    for line in lines[2:]:
        assert re.fullmatch(
            r"\[\d+h\d\d\] - \[[^\]]+\]\[[^\]]+\] - "
            r"\[\d+\.\d\dkm\] - \[[^\]]+\] - (\[[ xO]\])+",
            line,
        ), line
        times.append(minutes(line[1:line.index("]")]))
        if distance is not None:
            assert line.split(" - ")[-1].count("[") == distance, line
    assert times == sorted(times) and times[-1] == elapsed
    return elapsed, lines[2:]


def check_example(directory):
    completed = run(directory, ROOT / "examples/network.txt", ROOT / "examples/trains.txt")
    assert completed.returncode == 0, completed.stderr
    assert "CityA -> CityB" in completed.stdout and "(2 trips)" in completed.stdout
    first, _ = result(directory, "TrainAB", "14h10")
    second, _ = result(directory, "TrainBA", "14h24")
    result(directory, "TrainAC", "14h20")
    average = next(line for line in completed.stdout.splitlines() if "CityA -> CityB" in line)
    assert minutes(average.split()[4]) in {(first + second) // 2, (first + second + 1) // 2}


def check_traffic(directory):
    network = "Node A\nNode B\nRail A B 20 250\n"
    trains = (
        "Slow 80 0.05 40 30 A B 14h10 00h00\n"
        "Fast 60 0.05 412 40 A B 14h11 00h00\n"
        "Reverse 60 0.05 412 40 B A 14h12 00h00\n"
    )
    completed = scenario(directory, network, trains)
    assert completed.returncode == 0, completed.stderr
    slow, _ = result(directory, "Slow", "14h10", 20)
    fast, fast_lines = result(directory, "Fast", "14h11", 20)
    _, reverse_lines = result(directory, "Reverse", "14h12", 20)
    assert fast + 1 < slow and any("[Overtake / " in line for line in fast_lines)
    assert any("[Waiting for rail]" in line and "[O]" in line for line in reverse_lines)
    reverse_start = next(line for line in reverse_lines if "[Speed up]" in line)
    assert minutes(reverse_start[1:reverse_start.index("]")]) + 2 >= slow
    assert scenario(directory, network, trains).stdout == completed.stdout
    assert result(directory, "Fast", "14h11", 20)[1] == fast_lines
    for seed in range(20):
        completed = scenario(directory, network, trains, seed=str(seed))
        assert completed.returncode == 0, completed.stderr
        logs = "".join(file.read_text() for file in directory.glob("*.result"))
        if "[Station event]" in logs and "Rail event]" in logs:
            break
    else:
        raise AssertionError("no seed exercised both event types")


def check_route(directory):
    network = (
        "Node A\nNode B\nNode C\n"
        "Rail A C 8 15\nRail A B 5 250\nRail B C 5 250\n"
    )
    completed = scenario(directory, network, "ViaB 60 0.05 412 40 A C 09h00 00h03\n")
    assert completed.returncode == 0, completed.stderr
    _, lines = result(directory, "ViaB", "09h00")
    assert any("[A][B]" in line for line in lines)
    assert any("[B][C]" in line and "[Stopped at station]" in line for line in lines)
    assert all("[A][C]" not in line for line in lines)
    completed = scenario(directory, network, "Direct 60 0.05 412 40 A C 09h00 01h00\n")
    assert completed.returncode == 0, completed.stderr
    assert all("[A][C]" in line for line in result(directory, "Direct", "09h00")[1])


def check_errors(directory):
    network = "Node A\nNode B\nNode C\nRail A B 20 250\n"
    train = "T 60 0.05 412 40 A B 14h10 00h00\n"
    cases = (
        (network + "Rail A Missing 20 250\n", train, "network.txt:5: unknown node"),
        (network + "Rail A B 0 250\n", train, "invalid rail length"),
        (network, train.replace("14h10", "24h00"), "trains.txt:1: time out of range"),
        (network, train.replace("A B", "A C"), "no route for T"),
        (network, train * 2, "duplicate result filename"),
        (network, train.replace("412", "1"), "positive net acceleration"),
    )
    for rails, trains, message in cases:
        completed = scenario(directory, rails, trains)
        assert completed.returncode != 0 and message in completed.stderr, completed.stderr
        assert not list(directory.glob("*.result"))
    completed = run(directory)
    assert completed.returncode != 0 and "Usage:" in completed.stderr
    completed = run(directory, "--help")
    assert completed.returncode == 0 and "Train file" in completed.stdout


for check in (check_example, check_traffic, check_route, check_errors):
    with test_directory() as directory:
        check(directory)
    print(f"{check.__name__}: OK")
