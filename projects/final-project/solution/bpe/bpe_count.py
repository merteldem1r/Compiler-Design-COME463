"""bpe_count.py: BPE token counts of the same programs in Anka, Python and OCaml.

Each program in programs/ exists as NAME.fpl, NAME.py and NAME.ml, written to do the
same thing and print the same output, without comments. We count tokens with two
OpenAI tokenizers from tiktoken: cl100k_base (GPT-4) and o200k_base (GPT-4o).

Run from the repo root: .venv/bin/python projects/final-project/solution/bpe/bpe_count.py
"""
import pathlib
import tiktoken

HERE = pathlib.Path(__file__).parent / "programs"
LANGS = [("Anka", ".fpl"), ("Python", ".py"), ("OCaml", ".ml")]
ENCODINGS = ["cl100k_base", "o200k_base"]

names = sorted(p.stem for p in HERE.glob("*.fpl"))
for enc_name in ENCODINGS:
    enc = tiktoken.get_encoding(enc_name)
    print(f"\n{enc_name}")
    print(f"| Program | {' | '.join(lang for lang, _ in LANGS)} |")
    print("|---|" + "---|" * len(LANGS))
    totals = [0] * len(LANGS)
    for name in names:
        counts = []
        for i, (_, ext) in enumerate(LANGS):
            text = (HERE / (name + ext)).read_text()
            n = len(enc.encode(text))
            counts.append(n)
            totals[i] += n
        print(f"| {name} | {' | '.join(str(c) for c in counts)} |")
    print(f"| **total** | {' | '.join(f'**{t}**' for t in totals)} |")
