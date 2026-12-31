"""python3 tests/test_feedback.py"""
import hashlib, json, os, sys, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
import feedback

KNOWN = {"brogue": "brogue", "pb community market": "market"}


def issue(number, label, by="anna", app="Brogue", model="PB634", firmware="U634.6.10.3425", text="_No response_", **more):
    body = f"### Application\n\n{app}\n\n### Reader model\n\n{model}\n\n### Firmware\n\n{firmware}\n\n" \
           f"### Version of the application\n\n0.3.10\n\n### Comment\n\n{text}"
    events = [{"createdAt": t, "label": {"name": "approved"}} for t in more.pop("approved", [])]
    labels = [label] + (["approved"] if events else [])
    return {"number": number, "state": "OPEN", "stateReason": None, "body": body, "createdAt": "2026-12-27T01:00:00Z",
            "lastEditedAt": None, "author": {"login": by} if by else None, "editor": None,
            "labels": {"nodes": [{"name": n} for n in labels]}, "timelineItems": {"nodes": events}, **more}


class Feedback(unittest.TestCase):
    def test_confirmations_count_once_for_an_account(self):
        result, todo = feedback.collect([
            issue(1, "works"), issue(2, "works"), issue(3, "works", by="boris"),
            issue(4, "works", model="Verta", firmware="U635.6.12.1004"),
            issue(5, "works", model="PocketBook 743K3", firmware="_No response_", by="cyril"),
            issue(6, "works", app="Unknown"), issue(7, "works", by=None),
            issue(8, "works", by="spam", state="CLOSED", stateReason="NOT_PLANNED"),
            issue(9, "works", model="mine", firmware="new", by="dana"),
        ], KNOWN)
        self.assertEqual(result["apps"], {"brogue": {"works": {"634": 2, "635": 1, "743k3": 1}, "firmware": {"634": ["6.10"], "635": ["6.12"]}}})
        self.assertEqual(todo, {n: "close" for n in (1, 2, 3, 4, 5, 7)})

    def test_confirmations_from_elsewhere(self):
        result, _ = feedback.collect([issue(1, "works")], KNOWN, {"brogue": {"634": 2, "700": 1}, "gone": {"700": 1}})
        self.assertEqual(result["apps"], {"brogue": {"works": {"634": 3, "700": 1}, "firmware": {"634": ["6.10"]}}})

    def test_confirmations_sent_by_the_readers(self):
        def vote(**more):
            return json.dumps({"format": 1, "app": "brogue", "version": "0.3.10", "model": "634", "firmware": "6.10.3425",
                               "id": "0123456789abcdef", **more})
        old = {"f" * 16: {"firmware": "6.8", "version": "1"}}
        one = {"0123456789abcdef": {"firmware": "6.10.3425", "version": "0.3.10"}}
        votes = {"market": {"700": dict(old)}}
        bad = [None, "hello", "[]", "5", "[" * 100000, vote(app="gone"), vote(app=[]), vote(model="<b>"), vote(model="634\n"),
               vote(firmware="5.1"), vote(id="x"), vote(format=2)]
        self.assertEqual(feedback.take(votes, bad + [vote(), vote(), vote(model="743k3")], KNOWN), True)
        self.assertEqual(feedback.take(votes, [vote()], KNOWN), False)
        self.assertEqual(votes, {"market": {"700": old}, "brogue": {"634": one, "743k3": one}})
        flood = [vote(id=f"{i:016x}") for i in range(100)]
        self.assertTrue(feedback.take(votes, flood, KNOWN))
        self.assertEqual(len(votes["brogue"]["634"]), 1 + feedback.MAX_NEW)
        self.assertEqual(feedback.add({"market": {"700": 1}}, {"market": {"700": ["a"], "710": ["b"]}, "brogue": {"634": []}}),
                         {"market": {"700": 2, "710": 1}})

    def test_firmware_of_the_confirmations(self):
        self.assertEqual([feedback.short(f) for f in ("U634.6.10.3425", "6.8.1", "6.8", "U743K3.6.10.2854", "", "none", "5.17")],
                         ["6.10", "6.8", "6.8", "6.10", "", "", ""])
        votes = {"brogue": {"634": {"a": {"firmware": "6.10.1"}, "b": {"firmware": "6.8.2"}, "c": {"firmware": "6.10.2"}}}}
        result, _ = feedback.collect([issue(1, "works", firmware="U634.6.9.1")], KNOWN, feedback.add({"market": {"700": 1}}, votes), votes)
        self.assertEqual(result["apps"], {"brogue": {"works": {"634": 4}, "firmware": {"634": ["6.8", "6.9", "6.10"]}},
                                          "market": {"works": {"700": 1}}})
        vote = {"format": 1, "app": "brogue", "model": "634", "firmware": "6.10", "id": "0" * 16, "version": "<b>"}
        taken = {}
        feedback.take(taken, [json.dumps(vote)], KNOWN)
        self.assertEqual(taken["brogue"]["634"]["0" * 16], {"firmware": "6.10", "version": ""})

    def test_a_reader_takes_its_confirmation_back(self):
        key = "a" * 64
        vote = {"format": 1, "app": "brogue", "model": "634", "firmware": "6.10.3425", "id": hashlib.sha256(key.encode()).hexdigest()[:16]}
        sent, undone, forged = (json.dumps({**vote, **more}) for more in ({}, {"undo": key}, {"undo": "b" * 64}))
        for texts, count in (([sent, forged], 1), ([sent, undone], 0), ([sent, undone], 0), ([sent, undone, sent], 1), ([undone], 0),
                             ([undone, json.dumps({**vote, "undo": ["\ud800"]})], 0)):
            votes = votes if texts == [undone] else {}
            feedback.take(votes, texts, KNOWN)
            self.assertEqual(len(votes["brogue"]["634"]), count)

    def test_stars(self):
        def key(n):
            return f"{n:064x}"
        def number(n):
            return hashlib.sha256(key(n).encode()).hexdigest()[:16]
        def rate(stars, n=1, **more):
            return json.dumps({"format": 2, "app": "brogue", "version": "0.3.10", "model": "634", "firmware": "6.10.3425",
                               "stars": stars, "id": number(n), **more})
        def given(texts, ratings=None):
            ratings = {} if ratings is None else ratings
            feedback.take_stars(ratings, texts, KNOWN)
            return sorted(r["stars"] for r in ratings.get("brogue", {}).values())
        self.assertEqual(given([None, "[]", rate(6), rate(-1), rate(True), rate("5"), rate(4.5), rate(5, app="gone"), rate(5, id="x"),
                                rate(5, format=1), rate(5, firmware="5.1"), rate(5, model="<b>")]), [])
        first, second, back = rate(2), rate(5, 2, replaces=key(1)), rate(0, 3, replaces=key(2))
        for texts, result in (([first, first], [2]), ([first, second], [5]), ([first, second, back], []),
                              ([first, rate(1, 9, replaces=key(8))], [1, 2])):
            ratings = {}
            for _ in range(3):  # the same messages come again
                self.assertEqual(given(texts, ratings), result)
        self.assertEqual(len(given([rate(1, n) for n in range(50)])), feedback.MAX_NEW)
        votes = {}
        feedback.take(votes, [first], KNOWN)  # never a confirmation
        self.assertEqual(votes, {})
        ratings, result = {}, {"format": 1, "apps": {"market": {"works": {"700": 1}}}}
        feedback.take_stars(ratings, [rate(5, 1), rate(4, 2), rate(5, 3)], KNOWN)
        feedback.add_stars(result, {**ratings, "gone": {"a": {"stars": 1}}, "market": {}}, KNOWN)
        self.assertEqual(result["apps"], {"brogue": {"stars": [0, 0, 0, 1, 2]}, "market": {"works": {"700": 1}}})

    def test_text_waits_for_approval(self):
        result, todo = feedback.collect([issue(1, "comment", text="Good"), issue(2, "works", text="Runs well")], KNOWN)
        self.assertEqual(result["apps"], {"brogue": {"works": {"634": 1}, "firmware": {"634": ["6.10"]}}})
        self.assertEqual(todo, {})

    def test_approved_text(self):
        at = ["2026-12-27T02:00:00Z"]
        result, todo = feedback.collect([
            issue(1, "comment", text="Good\n\n\u202egame\u200b", approved=at),
            issue(2, "comment", text="x" * 1000, approved=at, state="CLOSED", stateReason="COMPLETED"),
        ], KNOWN)
        newest, first = result["apps"]["brogue"]["comments"]
        self.assertEqual(first, {"by": "anna", "date": "2026-12-27", "model": "634", "version": "0.3.10", "text": "Good game"})
        self.assertEqual(len(newest["text"]), 400)
        self.assertNotIn("works", result["apps"]["brogue"])
        self.assertEqual(todo, {1: "close"})

    def test_edit_after_approval_needs_another_one(self):
        entry = issue(1, "comment", text="Bad", approved=["2026-12-27T02:00:00Z"], lastEditedAt="2026-12-27T03:00:00Z")
        self.assertEqual(feedback.collect([entry], KNOWN), ({"format": 1, "apps": {}}, {1: "again"}))
        entry["timelineItems"]["nodes"].append({"createdAt": "2026-12-27T04:00:00Z", "label": {"name": "approved"}})
        self.assertIn("brogue", feedback.collect([entry], KNOWN)[0]["apps"])


unittest.main()
