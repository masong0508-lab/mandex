"""Navigate all contracts using actual Canvas pointer handlers in both layouts."""
import json
import os
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = [
    json.loads(line)
    for line in (ROOT / "test/fixtures/contracts_web.ndjson").read_text().splitlines()
]


def button(page, label):
    return page.evaluate(
        """label => {
            layoutTick();
            const original = btn, originalText = txt, originalUiText = uiText;
            let point;
            function locate(x, y) {
                const r = cv.getBoundingClientRect();
                point = [r.x + x * r.width / W, r.y + y * r.height / H];
            }
            btn = (x, y, w, h, text, fn, options) => {
                if (text === label) locate(x + w / 2, y + h / 2);
                original(x, y, w, h, text, fn, options);
            };
            txt = (text, x, y, ...args) => {
                if (text === label) locate(x, y - 4);
                originalText(text, x, y, ...args);
            };
            uiText = (text, x, y, w, h, ...args) => {
                const result = originalUiText(text, x, y, w, h, ...args);
                if (text === label) locate(x + w / 2, y + h / 2);
                return result;
            };
            try { draw() } finally {
                btn = original; txt = originalText; uiText = originalUiText;
            }
            return point;
        }""",
        label,
    )


def click(page, label):
    point = button(page, label)
    assert point is not None, (label, page.evaluate("[state, W, H]"))
    if page.evaluate("isPortrait()"):
        page.touchscreen.tap(*point)
    else:
        page.mouse.click(*point)


def find_page(page, label):
    while button(page, label) is None:
        current = page.evaluate("contractPage")
        if button(page, "PAGE >") is None:
            raise AssertionError(f"Missing contract card {label!r} on page {current + 1}")
        click(page, "PAGE >")
        if page.evaluate("contractPage") <= current:
            raise AssertionError(f"Missing contract card {label!r} through page {current + 1}")


def verify_play(page, index, fixture):
    actual = page.evaluate(
        """() => {
            const kinds = ['', 'walker', 'thrower', 'bat', 'shield', 'sprinter', 'boss', 'healer'];
            return {
                level, state, name: CL.name, men, walk: !!CL.walk,
                targets: targets.map(t => [kinds.indexOf(t.kind), t.range / V, t.hp, t.hpMax, t.armor]),
                stock: Object.entries(pw.left).every(([key, v]) => v === (key === CL.bonusPower ? 2 : 1))
            };
        }"""
    )
    assert actual == dict(
        level=1110 + index,
        state="play",
        name=fixture["name"],
        men=fixture["men"],
        walk=fixture["walk"],
        targets=[t[2:] for t in fixture["targets"]],
        stock=True,
    ), (fixture["name"], actual)


def verify_raw_layouts(page):
    assert page.evaluate("""() => {
        const catalog = new Map();
        function raw(layout) {
            COLS = layout.cols || 120;
            grid = new Uint8Array(COLS * ROWS);
            hp = new Float32Array(grid.length);
            anch = new Uint8Array(grid.length);
            targets = []; interiors = []; pads = []; tubes = [];
            layout.build();
            let hash = 2166136261;
            for (const m of grid) hash = Math.imul(hash ^ m, 16777619) >>> 0;
            return hash;
        }
        function check(hash, name) {
            for (const [id, cells] of catalog.get(hash) || []) {
                if (grid.length === cells.length && grid.every((m, i) => m === cells[i]))
                    throw new Error(name + ' duplicates contract ID ' + id);
            }
        }
        for (let i = 0; i < CONTRACTS.length; i++) {
            const hash = raw(CONTRACTS[i]), id = 1110 + i;
            check(hash, 'Contract ID ' + id);
            if (!catalog.has(hash)) catalog.set(hash, []);
            catalog.get(hash).push([id, grid]);
        }
        LEVELS.forEach((layout, i) => check(raw(layout), 'Campaign ID ' + i));
        TRIAL_META.forEach((_, i) => check(raw(trialLayout(i)), 'Packed Trial index ' + i));
        return LEVELS.length === 1110 && TRIAL_META.length === 1057 && CONTRACTS.length === 504;
    }""")


def navigate(page):
    page.add_init_script("window.requestAnimationFrame=()=>0; localStorage.clear()")
    page.goto((ROOT / "web/index.html").as_uri())
    page.evaluate("layoutTick()")
    page.locator("canvas").first.click()
    assert page.evaluate("state === 'menu'")
    click(page, "OPTIONS")
    click(page, "AUDIO")
    click(page, "CONTRACT MUSIC")
    assert page.evaluate("""() => {
        const o = JSON.parse(localStorage.getItem(SAVE_KEY)).opt;
        return o.contractMusic === false && !o.musicOff && !o.sfxOff && optVol() === 1;
    }""")
    click(page, "CONTRACT MUSIC")
    assert page.evaluate("OPT().contractMusic === true")
    click(page, "< MENU")
    click(page, "PLAY")
    click(page, "CONTRACTS")
    groups = [
        ("Demolition Contracts", 0, 16),
        ("Overtime Contracts", 16, 24),
        *((FIXTURES[i]["name"].split(" / ")[0], i, i + 4) for i in range(24, 96, 4)),
    ]
    assert page.evaluate("Array.from({length:24}, (_, i) => i).filter(contractUnlocked)") == [0, 1, 2, 16]
    assert page.evaluate("Array.from({length:480}, (_, i) => i + 24).every(contractUnlocked)")
    assert page.evaluate("CONTRACTS.length===504 && !contractUnlocked(504)")
    assert page.evaluate("contractResumeIndex(-1)===0 && contractGroupCleared(0)===0")
    assert page.evaluate("""() => {
      const old=PD.stars;
      try {
        PD.stars={};
        for(let g=0;g<122;g++){
          const first=contractGroupFirst(g),n=contractGroupSize(g);let expected=0;
          for(let j=0;j<n;j++){PD.stars[CONTRACT_START+first+j]=j%5;expected+=Math.min(3,j%5)}
          const p=contractGroupSummary(g);
          if(p.n!==n||p.clear!==n-Math.ceil(n/5)||p.stars!==expected)return false;
        }
        return true;
      } finally {PD.stars=old}
    }""")
    # A fresh directory has no district to finish. Enter a partial district via
    # the real pointer/touch button, then confirm its last job drops off the route.
    click(page, "FINISH DISTRICT")
    assert page.evaluate("state==='select' && contractGroup===-1 && contractReview===-1")
    page.evaluate("PD.stars={1110:1,1134:1,1136:2,1490:1,1491:2,1492:3}; pdSave()")
    click(page, "FINISH DISTRICT")
    assert page.evaluate("state==='play' && level===1493")
    page.evaluate("onWin()")
    page.keyboard.press("Escape")
    click(page, "FINISH DISTRICT")
    assert page.evaluate("state==='play' && level===1135")
    page.keyboard.press("Escape")
    page.evaluate("PD.stars={}; pdSave(); goSelect(); selTab=6; contractGroup=-1; contractPage=0")
    click(page, "PERFECT DISTRICT")
    assert page.evaluate("state==='select' && contractReview===-1")
    # A completely cleared group with one missing star rating outranks a
    # group with two. The incomplete group must not enter the replay route.
    page.evaluate("PD.stars={1134:2,1135:3,1136:3,1137:3,1138:1,1139:2,1140:3,1141:3,1490:2,1491:3,1492:3}; pdSave()")
    click(page, "PERFECT DISTRICT")
    assert page.evaluate("state==='play' && level===1134")
    page.evaluate("men=2; onWin()")
    page.keyboard.press("Escape")
    click(page, "PERFECT DISTRICT")
    assert page.evaluate("state==='play' && level===1138")
    page.keyboard.press("Escape")
    page.evaluate("PD.stars={}; pdSave(); goSelect(); selTab=6; contractGroup=-1; contractPage=0")
    assert page.evaluate("""() => {
        const old=PD.stars;
        let reads=0;
        PD.stars=new Proxy(old,{get(target,key){if(Number(key)>=CONTRACT_START)reads++;return target[key]}});
        try {
            draw();
            reads=0;
            for(let frame=0;frame<10;frame++)draw();
            return reads===0;
        } finally {PD.stars=old}
    }""")
    click(page, "NEXT OPEN JOB")
    assert page.evaluate("contractReview===0 && !!contractPlan")
    page.evaluate("goSelect();selTab=6;contractGroup=-1;contractPage=0")
    # Read-only, cross-group wrap and fully cleared behavior; restore the
    # original save object before the normal pointer tests.
    assert page.evaluate("""() => {
        const old=PD.stars;
        try {
            for (let i=0;i<CONTRACTS.length;i++) {
                PD.stars={};
                for(let j=0;j<CONTRACTS.length;j++)if(i!==j)PD.stars[CONTRACT_START+j]=3;
                if(contractResumeIndex(121)!==i||contractResumeIndex(0)!==i)return false;
            }
            PD.stars={};for(let i=0;i<CONTRACTS.length;i++)PD.stars[CONTRACT_START+i]=3;
            if(contractResumeIndex(0)!==-1||contractGroupCleared(0)!==16||contractStarIndex(0)!==-1)return false;
            for(let i=0;i<CONTRACTS.length;i++){
                PD.stars[CONTRACT_START+i]=1+i%2;
                if(contractStarIndex(121)!==i||contractStarIndex(0)!==i||contractPerfectIndex(121)!==i||contractPerfectIndex(0)!==i)return false;
                PD.stars[CONTRACT_START+i]=3;
            }
            PD.stars[CONTRACT_START]=1;PD.stars[CONTRACT_START+24]=2;
            return contractStarIndex(0)===0&&contractStarIndex(2)===24;
        } finally {PD.stars=old}
    }""")
    for name, first, end in groups:
        find_page(page, name)
        click(page, name)
        if first == 0:
            click(page, FIXTURES[3]["name"])
            assert page.evaluate("state === 'select' && contractReview === -1")
        for i in range(first, end):
            fixture = FIXTURES[i]
            label = fixture["name"].split(" / ")[-1]
            find_page(page, label)
            click(page, label)
            if i < 24:
                assert page.evaluate("contractReview === " + str(i) + " && !!contractPlan")
                click(page, "START MISSION")
            verify_play(page, i, fixture)
            # Use the production win hook to unlock successive authored jobs.
            # Leave the last one to the completion routing assertion below.
            if i != 95:
                page.evaluate("onWin()")
                page.keyboard.press("Escape")
        if end != 96:
            click(page, "< CONTRACT DISTRICTS")
    assert page.evaluate("""() => {
        PD.stars={60:3,1110:2}; PD.best={}; PD.contracts={0:1,71:3,72:3,1:4};
        pdSave(); pdLoad();
        if (PD.stars[60]!==3||PD.stars[1110]!==2||PD.stars[1134]!==1||PD.stars[1205]!==3||PD.stars[1135]) return false;
        if (PD.stars[1111]||PD.contracts) return false;
        importPr58Progress({stars:{60:1,61:2},best:{61:998}});
        if (PD.stars[1110]!==2||PD.stars[1111]!==2||PD.best[1111]!==998||PD.stars[60]!==3) return false;
        score=8791; men=2; state='win'; onWin(); nextAfterWin();
        return state==='select'&&PD.best[1205]===8791&&PD.stars[1205]===3&&LEVELS.length===1110;
    }""")
    # Exercise real pagination beyond the recovered catalog and the final
    # appended mission. Do not regenerate the immutable 96 archive fixtures.
    click(page, "< CONTRACT DISTRICTS")
    for i in (96, 239, 383, 384, 407, 408, 455, 456, 467, 479, 480, 491, 503):
        name, men, walk = page.evaluate(
            "i => [CONTRACTS[i].name, CONTRACTS[i].men, CONTRACTS[i].walk]", i)
        group, mode = name.split(" / ")
        find_page(page, group)
        click(page, group)
        find_page(page, mode)
        click(page, mode)
        if i >= 456:
            assert page.evaluate("contractReview===" + str(i) + " && !!contractPlan")
            click(page, "START MISSION")
        assert page.evaluate("state==='play' && level===" + str(1110 + i))
        actual = page.evaluate("() => [CL.name, men, !!CL.walk, targets.length]")
        assert actual[:3] == [name, men, walk] and actual[3] >= 2, actual
        if 456 <= i < 480:
            assert page.evaluate("tubes.map(t => t.col)") == ["#ff9a3c", "#4fd0ff", "#8cff5a"]
        page.evaluate("onWin()")
        page.keyboard.press("Escape")
        click(page, "< CONTRACT DISTRICTS")
        assert page.evaluate("contractPage===Math.floor(contractGroupOf(" + str(i) + ")/(isPortrait()?8:16))")
        assert button(page, group) is not None
    assert page.evaluate("PD.stars[1493]>0 && PD.stars[1517]>0 && PD.stars[1565]>0 && PD.stars[1566]>0 && PD.stars[1589]>0 && PD.stars[1205]===3")


with sync_playwright() as p:
    browser = p.chromium.launch(executable_path=os.getenv("CHROMIUM"))
    for width, height in [(960, 540), (390, 844)]:
        page = browser.new_page(viewport={"width": width, "height": height}, has_touch=True)
        navigate(page)
        if width == 960:
            verify_raw_layouts(page)
            # Exercise the actual sling, physics and tube transfer on each
            # dispatch route, independent of the directory win-hook checks.
            assert page.evaluate("""() => {
                const pulls=[[-48,76],[-76,44],[-90,-16]];
                let hits=0;
                for(let i=456;i<480;i++)for(let j=0;j<3;j++){
                    if(!startContract(i))throw Error('Locked job '+i);
                    man.x=SX+pulls[j][0];man.y=SY+pulls[j][1];launch();
                    for(let step=0;step<42&&!man.tubeT;step++)update(1/60);
                    const t=tubes[j];
                    if(!(man.tubeT>0&&t.pulseAt===time&&man.x>=t.bx&&man.x<=t.bx+16))
                        throw Error('Missed job '+i+' inlet '+j);
                    hits++;
                }
                return hits;
            }""") == 72
        page.close()
    browser.close()

print("CONTRACT_BROWSER_LIVE_PASS 192 recovered and 26 expanded public loads by pointer and touch, full catalog disjointness and 72 tube transfers")
