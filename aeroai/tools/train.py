#!/usr/bin/env python3
"""Trains AeroAI's on-device topic classifier and generates C headers.

Outputs: src/kb_data.h (fact base) and src/model_weights.h (int8 MLP).
The tokenizer below mirrors src/textproc.c exactly.
Usage: python3 tools/train.py
"""
import os, re, random
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src")
TOPICS = ["ATMOS", "BERN", "AIRFOIL", "WING", "VISC", "SIMIL", "POT", "PERF", "COMPR"]
TOPIC_NAMES = ["Atmosphere & fluid properties", "Bernoulli, Pitot & wind tunnels",
               "Airfoils & thin airfoil theory", "Finite wings & induced drag",
               "Viscous flow & boundary layers", "Similarity & Reynolds number",
               "Potential flow & circulation", "Drag polar & performance",
               "Compressibility limits"]
DIM, HID = 1024, 48

STOP = set("""a an the of to in is are be for on at by with as and or that this which what it its from into
than then their there these those does do can how why when where will would should could has have had was
were been being if so such any all each also only about following statement true correct best describes
called one s t""".split())
SYN = {"speed": "velocity", "airspeed": "velocity", "ar": "aspect ratio", "aoa": "angle attack",
       "bl": "boundary layer", "cl": "lift coefficient", "cd": "drag coefficient",
       "cdi": "induced drag coefficient", "cp": "pressure coefficient", "re": "reynolds",
       "reynold": "reynolds", "lifting": "lift", "bigger": "higher", "greater": "higher",
       "larger": "higher", "more": "higher", "less": "lower", "smaller": "lower", "fewer": "lower",
       "rises": "increases", "raises": "increases", "grows": "increases", "reduces": "decreases",
       "reduced": "decreased", "lowers": "decreases", "drops": "decreases", "falls": "decreases",
       "centre": "center", "aerofoil": "airfoil", "vortices": "vortex", "wingtip": "tip",
       "l": "lift", "d": "drag", "ld": "lift drag", "convergent": "area decreases",
       "converging": "area decreases", "divergent": "area increases", "diverging": "area increases"}


def stem(w):
    n = len(w)
    if w and w[0].isdigit() and "." in w:
        if all(c.isdigit() or c == "." for c in w):
            w = w.rstrip("0")
            if w.endswith("."):
                w = w[:-1]
        return w
    if n <= 3:
        return w
    if w.endswith("sses") and n > 4:
        w = w[:-2]
    elif w.endswith("ies") and n > 4:
        w = w[:-3] + "y"
    elif w[-1] == "s" and w[-2] not in "sui" and n > 3:
        w = w[:-1]
    n = len(w)
    if w.endswith("ing") and n > 5:
        w = w[:-3]
    elif w.endswith("edly") and n > 6:
        w = w[:-4]
    elif w.endswith("ed") and n > 4:
        w = w[:-2]
    elif w.endswith("ally") and n > 6:
        w = w[:-4]
    elif w.endswith("ly") and n > 4:
        w = w[:-2]
    elif w.endswith("ation") and n > 6:
        w = w[:-3]
    elif w.endswith("ity") and n > 6:
        w = w[:-3]
    if len(w) > 4 and w[-1] == "e":
        w = w[:-1]
    return w


def push(out, w):
    w = w[:23]
    if w in STOP:
        return
    w = stem(w)
    if w:
        out.append(w)


def raw_words(s):
    """char loop identical to textproc.c"""
    words, cur = [], ""
    s = s.lower() + "\0"
    for i, c in enumerate(s[:-1]):
        isal = c.isascii() and c.isalnum()
        isnum_dot = c == "." and cur and cur[-1].isdigit() and s[i + 1].isascii() and s[i + 1].isdigit()
        if isal or isnum_dot:
            if len(cur) < 23:
                cur += c
        else:
            if cur:
                words.append(cur)
            cur = ""
    if cur:
        words.append(cur)
    return words


def tokenize(s):
    out = []
    for w in raw_words(s):
        w = w[:23]
        if w in SYN:
            for p in SYN[w].split():
                push(out, p)
        else:
            push(out, w)
    return out[:200]


def fnv(s):
    h = 2166136261
    for ch in s.encode():
        h ^= ch
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def features(toks):
    f = [fnv(t) % DIM for t in toks]
    f += [fnv(toks[i] + "_" + toks[i + 1]) % DIM for i in range(len(toks) - 1)]
    return f[:400]


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


TEMPLATES = ["what is {k}", "define {k}", "why does {k} change", "how does {k} affect lift",
             "what happens to {k} when", "which statement about {k} is true", "explain {k}",
             "{k} depends on", "the effect of {k}", "what causes {k}", "{k} is important because",
             "how is {k} measured", "find the {k}", "calculate {k}"]
KEYS = {
    "ATMOS": ["altitude", "standard atmosphere", "sea level", "lapse rate", "troposphere", "stratosphere",
              "density altitude", "pressure altitude", "temperature", "equation of state", "hydrostatic",
              "speed of sound", "sutherland viscosity", "perfect gas", "gas constant"],
    "BERN": ["bernoulli", "pitot tube", "venturi", "throat", "continuity", "dynamic pressure",
             "stagnation pressure", "total pressure", "static pressure", "manometer", "wind tunnel test section",
             "contraction ratio", "pressure coefficient", "equivalent airspeed", "streamline", "airspeed indicator"],
    "AIRFOIL": ["airfoil", "camber", "chord line", "thin airfoil theory", "angle of attack", "stall",
                "flaps", "slats", "aerodynamic center", "center of pressure", "quarter chord", "naca 2412",
                "zero lift angle", "kutta condition", "lift slope 2 pi", "moment coefficient", "leading edge"],
    "WING": ["induced drag", "aspect ratio", "downwash", "wingtip vortex", "elliptical lift distribution",
             "span efficiency", "finite wing", "lifting line", "winglet", "induced angle", "taper ratio",
             "horseshoe vortex", "finite wing lift slope"],
    "VISC": ["boundary layer", "skin friction", "laminar", "turbulent", "transition", "separation",
             "adverse pressure gradient", "no slip", "shear stress", "pressure drag", "form drag",
             "golf ball dimples", "drag crisis", "flat plate", "viscosity"],
    "SIMIL": ["reynolds number", "mach number", "dynamic similarity", "dimensional analysis",
              "buckingham pi", "wind tunnel model", "similarity parameters", "force coefficient",
              "scale model", "inertial forces viscous forces"],
    "POT": ["potential flow", "source", "sink", "doublet", "vortex flow", "circulation", "kutta joukowski",
            "d alembert paradox", "cylinder", "magnus effect", "stream function", "velocity potential",
            "laplace equation", "rankine oval", "vorticity", "starting vortex", "panel method"],
    "PERF": ["drag polar", "lift to drag ratio", "maximum l/d", "stall speed", "level flight", "glide angle",
             "glide range", "rate of climb", "power required", "thrust required", "wing loading",
             "minimum drag", "endurance", "range", "ceiling", "load factor", "ground effect", "parasite drag"],
    "COMPR": ["compressibility", "incompressible", "mach 0.3", "prandtl glauert", "critical mach number",
              "drag divergence", "compressible flow", "density change"],
}


def main():
    random.seed(1)
    np.random.seed(1)
    facts = []
    for line in open(os.path.join(HERE, "kb.txt")):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        t, f = line.split("|", 1)
        facts.append((TOPICS.index(t), f))

    # training set
    X, Y = [], []
    for t, f in facts:
        toks = tokenize(f)
        X.append(features(toks)); Y.append(t)
        for _ in range(25):
            keep = [w for w in toks if random.random() > 0.45]
            if len(keep) >= 2:
                X.append(features(keep)); Y.append(t)
    for name, keys in KEYS.items():
        t = TOPICS.index(name)
        for k in keys:
            for tpl in TEMPLATES:
                X.append(features(tokenize(tpl.format(k=k)))); Y.append(t)
    n = len(X)
    Xd = np.zeros((n, DIM), np.float32)
    for i, f in enumerate(X):
        for j in f:
            Xd[i, j] += 1.0
    Xd = np.minimum(Xd, 1.0)
    Y = np.array(Y)
    idx = np.random.permutation(n); Xd, Y = Xd[idx], Y[idx]
    nval = n // 10
    Xv, Yv, Xt, Yt = Xd[:nval], Y[:nval], Xd[nval:], Y[nval:]

    # MLP: DIM -> HID (relu) -> 9 softmax, Adam
    W1 = np.random.randn(DIM, HID).astype(np.float32) * 0.05
    b1 = np.zeros(HID, np.float32)
    W2 = np.random.randn(HID, len(TOPICS)).astype(np.float32) * 0.1
    b2 = np.zeros(len(TOPICS), np.float32)
    params = [W1, b1, W2, b2]
    m = [np.zeros_like(p) for p in params]; v = [np.zeros_like(p) for p in params]
    lr, step = 0.01, 0
    for epoch in range(40):
        perm = np.random.permutation(len(Xt))
        for s in range(0, len(Xt), 64):
            bi = perm[s:s + 64]; xb, yb = Xt[bi], Yt[bi]
            h = np.maximum(0, xb @ W1 + b1)
            z = h @ W2 + b2
            z -= z.max(1, keepdims=True); p = np.exp(z); p /= p.sum(1, keepdims=True)
            g = p; g[np.arange(len(yb)), yb] -= 1; g /= len(yb)
            gW2 = h.T @ g + 1e-4 * W2; gb2 = g.sum(0)
            gh = (g @ W2.T) * (h > 0)
            gW1 = xb.T @ gh + 1e-4 * W1; gb1 = gh.sum(0)
            step += 1
            for i, gr in enumerate([gW1, gb1, gW2, gb2]):
                m[i] = 0.9 * m[i] + 0.1 * gr; v[i] = 0.999 * v[i] + 0.001 * gr * gr
                mh = m[i] / (1 - 0.9 ** step); vh = v[i] / (1 - 0.999 ** step)
                params[i] -= lr * mh / (np.sqrt(vh) + 1e-8)
    def acc(X_, Y_, A, B, C, D):
        return ((np.maximum(0, X_ @ A + B) @ C + D).argmax(1) == Y_).mean()
    print("train acc %.3f  val acc %.3f" % (acc(Xt, Yt, W1, b1, W2, b2), acc(Xv, Yv, W1, b1, W2, b2)))

    # int8 quantization
    s1 = np.abs(W1).max() / 127.0; s2 = np.abs(W2).max() / 127.0
    q1 = np.round(W1 / s1).astype(np.int8); q2 = np.round(W2 / s2).astype(np.int8)
    print("quantized val acc %.3f" % acc(Xv, Yv, q1 * s1, b1, q2 * s2, b2))

    with open(os.path.join(SRC, "model_weights.h"), "w") as fo:
        fo.write("/* generated by tools/train.py - int8 topic classifier */\n")
        fo.write("#define MODEL_DIM %d\n#define MODEL_HID %d\n#define MODEL_OUT %d\n" % (DIM, HID, len(TOPICS)))
        fo.write("static const float MODEL_S1=%.9gf, MODEL_S2=%.9gf;\n" % (s1, s2))
        fo.write("static const signed char MODEL_W1[%d][%d]={\n" % (DIM, HID))
        for r in q1:
            fo.write("{" + ",".join(str(int(x)) for x in r) + "},\n")
        fo.write("};\nstatic const float MODEL_B1[%d]={%s};\n" % (HID, ",".join("%.6gf" % x for x in b1)))
        fo.write("static const signed char MODEL_W2[%d][%d]={\n" % (HID, len(TOPICS)))
        for r in q2:
            fo.write("{" + ",".join(str(int(x)) for x in r) + "},\n")
        fo.write("};\nstatic const float MODEL_B2[%d]={%s};\n" % (len(TOPICS), ",".join("%.6gf" % x for x in b2)))

    with open(os.path.join(SRC, "kb_data.h"), "w") as fo:
        fo.write("/* generated by tools/train.py from tools/kb.txt */\n")
        fo.write("#define KB_N %d\n#define KB_TOPICS %d\n" % (len(facts), len(TOPICS)))
        fo.write("static const char *KB_TOPIC_NAME[%d]={%s};\n" % (len(TOPICS), ",".join(cstr(x) for x in TOPIC_NAMES)))
        fo.write("static const unsigned char KB_TOPIC[%d]={%s};\n" % (len(facts), ",".join(str(t) for t, _ in facts)))
        fo.write("static const char *KB_FACT[%d]={\n" % len(facts))
        for _, f in facts:
            fo.write(cstr(f) + ",\n")
        fo.write("};\n")
    print("facts:", len(facts), "examples:", n)
    # parity check sample for the C side
    print("FEATCHECK", features(tokenize("Induced drag decreases as the aspect ratio increases; what's the stall speed?")))
    print("FEATCHECK2", features(tokenize("Dynamically similar flows: e = 1.0, Re 5.20e5, convergent duct 0.30")))


if __name__ == "__main__":
    main()
