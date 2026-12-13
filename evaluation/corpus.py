"""Measure reference reading on a local SpeechOcean762 checkout (Python 3.9+)."""
import argparse
import csv
import ctypes as ct
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path


class Phone(ct.Structure):
    _fields_ = [
        ("expected", ct.c_char_p), ("detected", ct.c_char_p),
        ("word", ct.c_int), ("start", ct.c_int), ("end", ct.c_int),
        ("score", ct.c_float),
    ]


class Result(ct.Structure):
    _fields_ = [
        ("text", ct.c_char_p), ("choice", ct.c_int), ("score", ct.c_float),
        ("match", ct.c_float), ("confidence", ct.c_float),
        ("word_count", ct.c_int), ("phone_count", ct.c_int),
        ("words", ct.c_void_p), ("phones", ct.POINTER(Phone)),
    ]


class Options(ct.Structure):
    _fields_ = [(name, ct.c_float) for name in ("match", "margin", "asr", "strictness")]


def initialize(library, model):
    global lib, engine
    lib = ct.CDLL(str(library.resolve()))
    lib.gop_create.restype = ct.c_void_p
    lib.gop_phone_features.restype = ct.POINTER(ct.c_double)
    lib.gop_quality.restype = ct.c_double
    engine = ct.c_void_p(lib.gop_create())
    if not engine or lib.gop_load_compact(engine, str(model).encode()):
        raise RuntimeError("Cannot load the compact model")
    # Keep rejected scores available for diagnostics. Reapply the default
    # threshold separately so a rejected recording never becomes a zero grade.
    if lib.gop_configure(engine, Options(0, .1, .35, 1)):
        raise RuntimeError("Cannot configure the engine")


def assess(case):
    key, path, age, accuracy, prompt = case
    result = Result()
    if lib.gop_set_age(engine, age) or lib.gop_wav(engine, str(path).encode()):
        raise ValueError(f"Invalid age or audio for {key}")
    status = lib.gop_read(engine, prompt.encode(), ct.byref(result))
    if status not in (0, 4, 5, 6):
        raise RuntimeError(f"Decoder error {status} for {key}")
    if status:
        return [key, age, accuracy, status, "", "", "", "", "", ""]
    features = lib.gop_phone_features(engine)[:14 * result.phone_count]
    phones = result.phones[:result.phone_count]
    return [
        key, age, accuracy, 0 if result.match >= .5 else 6,
        lib.gop_quality(engine), result.match, result.score,
        " ".join(p.expected.decode() for p in phones),
        " ".join(f"{p.score:.3f}" for p in phones),
        " ".join(f"{x:.6f}" for x in features),
    ]


def cases(root, split):
    scores = json.loads((root / "resource/scores.json").read_text())
    folder = root / split
    ages = dict(line.split() for line in (folder / "spk2age").read_text().splitlines())
    speakers = dict(line.split() for line in (folder / "utt2spk").read_text().splitlines())
    for line in (folder / "wav.scp").read_text().splitlines():
        key, path = line.split()
        record = scores[key]
        yield key, root / path, int(ages[speakers[key]]), record["accuracy"], record["text"]


def run(library, model, records, workers, output):
    with ProcessPoolExecutor(workers, initializer=initialize, initargs=(library, model)) as pool:
        writer = csv.writer(output)
        writer.writerow(["id", "age", "accuracy", "status", "quality", "match",
                         "diagnostic_grade", "expected_phones", "phone_scores", "features"])
        for row in pool.map(assess, records):
            writer.writerow(row)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("dataset", type=Path)
    parser.add_argument("split", choices=["train", "test"])
    parser.add_argument("output", type=Path)
    parser.add_argument("--model", type=Path, default=Path("vendor/pocketsphinx/model/en-us"))
    parser.add_argument("--workers", type=int, default=2)
    args = parser.parse_args()
    with args.output.open("w", newline="") as output:
        run(args.library, args.model, cases(args.dataset, args.split), args.workers, output)
