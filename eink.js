// The Morning Paper, drawn exactly as the e-ink board shows it:
// Waveshare ESP32-S3-ePaper-3.97 standing up (portrait): 480 x 800 pixels, black and white,
// with two greys for pictures (the panel's 4-grey mode). The firmware draws the same layout.
// Pages turn with the dial: The paper, Today's work, Right now.
// Parts not wired up yet (weather, shifts, daily corner, now playing) use sample content, marked SAMPLE.
(function () {
  let W = 480, H = 800, LAND = false; const M = 22;
  // the board stands up (480 x 800) or lies down (800 x 480); every page has a layout for each
  function orient(o) { LAND = o === "landscape"; W = LAND ? 800 : 480; H = LAND ? 480 : 800; }
  // Literata was drawn for e-readers; Atkinson Hyperlegible for legibility at small sizes.
  const SERIF = 'Literata, Georgia, serif', SANS = '"Atkinson Hyperlegible", Arial, sans-serif';
  // every app has a page number; the home screen (11) lays them out like a phone
  const PAGES = ["The Paper", "Work", "Clock", "Spotify", "Reach", "Weather", "Daily corner", "Emails", "View art", "Tarot", "Alarm", "Home"];
  const HOME = 11, BUILT = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10];
  const GRID = [0, 5, 3, 1, 4, 2, 6, 7, 8, 10, 9];            // reading order on the home screen (rest: empty squares for now)

  const SAMPLE = {
    shift: { where: "Timberline", time: "10:00 AM - 6:00 PM" },
    daily: { kind: "WORD OF THE DAY", title: "Sonder", text: "The realisation that each passer-by has a life as vivid and complex as your own." },
    weather: {
      dress: "Parka, toque and gloves. Boots with grip: the walk to class will be icy.",
      hours: [
        { t: "Now", icon: "cloud", temp: -6 }, { t: "2AM", icon: "night", temp: -7 }, { t: "4AM", icon: "snow", temp: -8, pop: 20 },
        { t: "6AM", icon: "snow", temp: -8, pop: 40 }, { t: "8:57", icon: "sunrise", temp: null }, { t: "11AM", icon: "sun", temp: -4 },
      ],
    },
    playing: { song: "Aruarian Dance", artist: "Nujabes", liked: false },
  };

  function wrap(ctx, text, maxW, maxLines) {
    const words = String(text || "").split(/\s+/).filter(Boolean), lines = [];
    let line = "";
    for (const w of words) {
      const t = line ? line + " " + w : w;
      if (ctx.measureText(t).width <= maxW) { line = t; continue; }
      if (line) lines.push(line);
      line = w;
      if (lines.length === maxLines) break;
    }
    if (line && lines.length < maxLines) lines.push(line);
    if (lines.join(" ").split(/\s+/).length < words.length && lines.length) {
      let last = lines[lines.length - 1];
      while (last && ctx.measureText(last + "...").width > maxW) last = last.replace(/\s*\S+$/, "");
      lines[lines.length - 1] = last + "...";
    }
    return lines;
  }
  function para(ctx, text, x, y, maxW, maxLines, lh) { for (const l of wrap(ctx, text, maxW, maxLines)) { ctx.fillText(l, x, y); y += lh; } return y; }
  const ascii = (s) => String(s || "").replace(/[‘’]/g, "'").replace(/[“”]/g, '"').replace(/[–—]/g, "-").replace(/…/g, "...");
  const rule = (ctx, y, h = 1, x0 = M, x1 = W - M) => ctx.fillRect(x0, y, x1 - x0, h);
  const vrule = (ctx, x, y0, y1) => ctx.fillRect(x, y0, 1, y1 - y0);
  const label = (ctx, t, y, x = M) => { ctx.font = `bold 14px ${SANS}`; ctx.fillText(t, x, y); };
  const sample = (ctx, x, y) => { if (BOARD) return; ctx.font = `bold 10px ${SANS}`; ctx.lineWidth = 1; const w = ctx.measureText("SAMPLE").width + 8; ctx.strokeRect(x - w, y - 10, w, 13); ctx.fillText("SAMPLE", x - w + 4, y); };
  let BOARD = false; // drawing for the real panel: the board adds the clock itself and has no sample stand-ins
  function statusIcons(ctx, y) { // wifi + battery, top right
    if (BOARD) return;
    const x = W - M;
    ctx.lineWidth = 1.5; ctx.strokeRect(x - 26, y - 10, 22, 11); ctx.fillRect(x - 4, y - 7, 2, 5); ctx.fillRect(x - 24, y - 8, 15, 7);
    for (let i = 0; i < 3; i++) { ctx.beginPath(); ctx.arc(x - 44, y + 1, 4 + i * 4, Math.PI * 1.25, Math.PI * 1.75); ctx.stroke(); }
    ctx.fillRect(x - 45.5, y - 0.5, 3, 3);
  }
  function footer(ctx, page, sub) {
    const music = page === 3 && (ed0.playing || !BOARD), beside = LAND && music; // beside the album
    const x0 = beside ? 504 : M, y = H - (LAND ? 36 : 40);
    rule(ctx, y, 1, x0);
    const n = 1 + detailCount(ed0, page), cur = sub == null ? 0 : sub + 1;
    const t = page === HOME ? "Turn: choose  -  Press: open"
      : music ? "Turn: skip  -  Press: like  -  Hold: home"
      : page === 4 && (ed0.reach || !BOARD) ? "Turn: next picture  -  Hold: home"
      : page === 9 ? "Press: draw a card  -  Hold: home"
      : page === 10 ? "Turn: choose  -  Press: change  -  Hold: home"
      : n > 1 ? "Turn: next  -  Hold: home" : "Hold: home";
    let z = 14; ctx.font = `${z}px ${SANS}`;
    const room = W - M - x0 - (n > 1 && !beside ? 20 * n + 10 : 0);
    while (ctx.measureText(t).width > room && z > 11) ctx.font = `${--z}px ${SANS}`;
    ctx.fillText(t, x0, H - (LAND ? 13 : 16));
    if (n < 2 || beside) return;
    const dy = LAND ? 4 : 0;
    for (let i = 0; i < n; i++) {
      const x = W - M - (n - 1 - i) * 18 - 5;
      ctx.beginPath(); ctx.arc(x, H - 21 + dy, 5, 0, Math.PI * 2);
      if (i === cur) ctx.fill(); else { ctx.lineWidth = 1.5; ctx.stroke(); }
    }
  }

  // ---- full versions: press the dial on page 1 or 2, turn to move between them ----
  function head(ctx, title, kicker) {
    statusIcons(ctx, 30);
    ctx.font = `bold 13px ${SANS}`; ctx.fillText(kicker, M, 34);
    ctx.font = `bold 32px ${SERIF}`; ctx.fillText(title, M, 70);
    rule(ctx, 84, 3);
  }
  // a paragraph that never runs off the page: shrinks a step if it has to
  function fill(ctx, text, y, bottom, font, sizes) {
    for (const size of sizes) {
      ctx.font = font(size); const lh = Math.round(size * 1.45);
      const lines = wrap(ctx, text, W - 2 * M, Math.floor((bottom - y) / lh));
      if (!lines.join(" ").endsWith("...") || size === sizes[sizes.length - 1]) { for (const l of lines) { ctx.fillText(l, M, y); y += lh; } return y; }
    }
  }
  function list(ctx, items, y, draw1) { for (const it of items) { if (y > H - 70) break; y = draw1(it, y); } return y; }
  const DETAILS = {
    8: (ed) => (galleryOf(ed).slice(1)).map((a) => (ctx) => painting(ctx, a)),
    0: (ed) => {
      const d = ed.daily || SAMPLE.daily;
      return [
        (ctx) => { head(ctx, "The whole story", ascii((ed.date || "").toUpperCase())); ctx.font = `bold 26px ${SERIF}`;
          const y = para(ctx, ascii(ed.headline || ""), M, 128, W - 2 * M, 3, 32);
          fill(ctx, ascii(ed.summary), y + 16, H - 60, (z) => `${z}px ${SERIF}`, [22, 20, 18]); },
        (ctx) => {
          head(ctx, ascii(d.title), ascii(d.kind));
          if (d.art) { // the whole painting, uncropped, as big as the page allows
            const img = artCache.get(d.art), maxW = W - 2 * M, maxH = Math.min(520, H - 190);
            let w = maxW, h = img ? maxW * img.height / img.width : maxW * 0.7;
            if (h > maxH) { h = maxH; w = img ? h * img.width / img.height : maxW; }
            const x = (W - w) / 2;
            pics.push({ box: [x, 110, w, h], img, contain: true });
            ctx.lineWidth = 1; ctx.strokeRect(x - 0.5, 109.5, w + 1, h + 1);
            ctx.font = `bold italic 22px ${SERIF}`; let y = para(ctx, ascii(d.title), M, 110 + h + 40, W - 2 * M, 2, 28);
            ctx.font = `17px ${SANS}`; ctx.fillText(ascii(d.text), M, y + 4);
            return;
          }
          const yy = fill(ctx, ascii(d.text), 132, H - 140, (z) => `italic ${z}px ${SERIF}`, [26, 22, 19]);
          if (d.prev_answer) { ctx.font = `bold 15px ${SANS}`; ctx.fillText("YESTERDAY'S ANSWER", M, yy + 30); ctx.font = `19px ${SERIF}`; para(ctx, ascii(d.prev_answer), M, yy + 56, W - 2 * M, 2, 24); }
        },
      ];
    },
    1: (ed) => ed.light ? [] : [
      (ctx) => { head(ctx, "Important", "EVERY EMAIL WAITING ON YOU");
        const mails = ed.emails || [];
        if (!mails.length) { ctx.font = `italic 20px ${SERIF}`; ctx.fillText("Nothing waiting on you.", M, 130); return; }
        list(ctx, mails, 126, (e, y) => {
          ctx.font = `bold 20px ${SERIF}`; y = para(ctx, ascii(e.subject), M, y, W - 2 * M, 2, 25);
          ctx.font = `16px ${SANS}`; ctx.fillText(wrap(ctx, ascii(e.from), W - 2 * M, 1)[0] || "", M, y);
          if (e.why) { ctx.font = `italic 17px ${SERIF}`; y = para(ctx, ascii(e.why), M, y + 22, W - 2 * M, 2, 22) - 22; }
          rule(ctx, y + 14); return y + 44;
        }); },
      (ctx) => { head(ctx, "Due this week", "FROM MOODLE");
        const due = ed.due || [];
        if (!due.length) { ctx.font = `italic 20px ${SERIF}`; ctx.fillText("Nothing due. Enjoy it.", M, 130); return; }
        list(ctx, due, 128, (d, y) => {
          ctx.font = `bold 15px ${SANS}`; ctx.fillText(ascii(d.when).toUpperCase() + (d.course ? "  -  " + ascii(d.course).toUpperCase() : ""), M, y);
          ctx.font = `19px ${SERIF}`; y = para(ctx, ascii(d.title), M, y + 26, W - 2 * M, 3, 25);
          rule(ctx, y - 8); return y + 22;
        }); },
      (ctx) => { head(ctx, "To do", "EVERYTHING ON THE LIST");
        const todos = ed.todos || [];
        if (!todos.length) { ctx.font = `italic 20px ${SERIF}`; ctx.fillText("Nothing on the list.", M, 130); return; }
        list(ctx, todos, 132, (t, y) => {
          ctx.lineWidth = 2; ctx.strokeRect(M, y - 15, 16, 16);
          ctx.font = `19px ${SANS}`; ctx.save(); const out = para(ctx, ascii(t), M + 28, y, W - 2 * M - 28, 3, 25); ctx.restore();
          return out + 14;
        }); },
    ],
  };
  const detailCount = (ed, page) => (DETAILS[page] ? DETAILS[page](ed || {}).length : 0);

  // ---- page 1: the paper ----
  function paper(ctx, ed) {
    ctx.font = `bold 40px ${SERIF}`; ctx.fillText(ed.edition === "evening" ? "Evening Paper" : "The Paper", M, 58);
    statusIcons(ctx, 30);
    rule(ctx, 72, 3); rule(ctx, 78);
    ctx.font = `bold 14px ${SANS}`; ctx.fillText(ascii((ed.date || "").toUpperCase()), M, 100);
    ctx.textAlign = "right"; ctx.font = `14px ${SANS}`; ctx.fillText(ed.updated ? "Printed " + ed.updated : "", W - M, 100); ctx.textAlign = "left";
    ctx.font = `bold 30px ${SERIF}`;
    let y = para(ctx, ascii(ed.headline || "No edition yet"), M, 146, W - 2 * M, 2, 36);
    ctx.font = `20px ${SERIF}`;
    y = para(ctx, ascii(ed.summary), M, y + 10, W - 2 * M, 9, 29);
    // shift today
    const known = "shift" in ed, sh = known ? ed.shift : SAMPLE.shift;
    y = Math.max(y + 14, 470);
    rule(ctx, y - 6);
    label(ctx, ed.edition === "evening" ? "WORK TOMORROW" : "WORK TODAY", y + 18); if (!known) sample(ctx, W - M, y + 17);
    if (sh) {
      ctx.font = `bold 22px ${SERIF}`; ctx.fillText(ascii(sh.where), M, y + 48);
      ctx.font = `20px ${SANS}`; ctx.textAlign = "right"; ctx.fillText(ascii(sh.time), W - M, y + 48); ctx.textAlign = "left";
    } else { ctx.font = `italic 20px ${SERIF}`; ctx.fillText("No shift. The day is yours.", M, y + 48); }
    if (ed.shift_tomorrow && ed.edition !== "evening") { ctx.font = `14px ${SANS}`; ctx.fillText("Tomorrow: " + ascii(ed.shift_tomorrow.where) + ", " + ascii(ed.shift_tomorrow.time), M, y + 70); }
    // the daily corner: a word, a prediction, or a piece of art (rotates through the week)
    const d = ed.daily || SAMPLE.daily, top = H - 220;
    rule(ctx, top, 3);
    label(ctx, ascii(d.kind), top + 26); if (!ed.daily || d.sample) sample(ctx, W - M, top + 25);
    if (d.art) { // a 436 x 110 strip, already cropped to shape by the museum's image server
      pics.push({ box: [M, top + 38, W - 2 * M, 110], img: artCache.get(d.art) });
      ctx.lineWidth = 1; ctx.strokeRect(M - 0.5, top + 37.5, W - 2 * M + 1, 111);
      // one caption line under the picture: title, then artist and date
      ctx.font = `bold italic 17px ${SERIF}`;
      const t = wrap(ctx, ascii(d.title), (W - 2 * M) * 0.62, 1)[0] || "";
      ctx.fillText(t, M, top + 172);
      const tw = ctx.measureText(t).width;
      ctx.font = `14px ${SANS}`; ctx.fillText(wrap(ctx, ascii(d.text), W - 2 * M - tw - 14, 1)[0] || "", M + tw + 14, top + 172);
      return;
    }
    ctx.font = `bold italic 34px ${SERIF}`; ctx.fillText(ascii(d.title), M, top + 72);
    ctx.font = `italic 19px ${SERIF}`; para(ctx, ascii(d.text), M, top + 104, W - 2 * M, d.prev_answer ? 2 : 3, 26);
    if (d.prev_answer) { ctx.font = `bold 14px ${SANS}`; ctx.fillText(wrap(ctx, "Yesterday's riddle: " + ascii(d.prev_answer), W - 2 * M, 1)[0] || "", M, top + 172); }
  }

  // ---- page 2: today's work ----
  function work(ctx, ed) {
    if (ed.light) {
      ctx.font = `bold 36px ${SERIF}`; ctx.fillText("Today's work", M, 56);
      statusIcons(ctx, 30); rule(ctx, 72, 3); rule(ctx, 78);
      ctx.font = `bold italic 40px ${SERIF}`; ctx.fillText("Day off.", M, 200);
      ctx.font = `italic 21px ${SERIF}`; para(ctx, "No emails, no deadlines, no list. Everything will still be here tomorrow.", M, 250, W - 2 * M, 4, 30);
      return;
    }
    ctx.font = `bold 36px ${SERIF}`; ctx.fillText("Today's work", M, 56);
    statusIcons(ctx, 30); rule(ctx, 72, 3); rule(ctx, 78);
    let y = 112;
    label(ctx, "IMPORTANT", y);
    const mails = (ed.emails || []).slice(0, 3);
    y += 30;
    if (!mails.length) { ctx.font = `italic 19px ${SERIF}`; ctx.fillText("Nothing waiting on you.", M, y); y += 30; }
    for (const e of mails) {
      ctx.fillRect(M, y - 9, 6, 6);
      ctx.font = `bold 19px ${SERIF}`; ctx.fillText(wrap(ctx, ascii(e.subject), W - 2 * M - 18, 1)[0] || "", M + 18, y);
      ctx.font = `16px ${SANS}`; ctx.fillText(wrap(ctx, ascii(e.from) + (e.why ? " - " + ascii(e.why) : ""), W - 2 * M - 18, 1)[0] || "", M + 18, y + 22);
      y += 54;
    }
    rule(ctx, y - 12);
    label(ctx, "DUE THIS WEEK", y + 14); y += 44;
    const due = (ed.due || []).slice(0, 5);
    if (!due.length) { ctx.font = `italic 19px ${SERIF}`; ctx.fillText("Nothing due. Enjoy it.", M, y); y += 30; }
    for (const d of due) {
      const m = String(d.when || "").match(/^(\w{3}),?\s+\w+\s+(\d{1,2})/);
      ctx.font = `bold 17px ${SANS}`; ctx.fillText(m ? `${m[1]} ${m[2]}` : "", M, y);
      ctx.font = `17px ${SANS}`; ctx.fillText(wrap(ctx, ascii((d.course ? d.course + ": " : "") + d.title), W - 2 * M - 70, 1)[0] || "", M + 70, y);
      y += 30;
    }
    rule(ctx, y - 8);
    label(ctx, "TO DO", y + 18); y += 48;
    // to-dos that just repeat a deadline are left out: the list above already has them
    const dueWords = (ed.due || []).map((d) => String(d.title).toLowerCase().split(/\W+/).filter((w) => w.length > 4));
    const todos = (ed.todos || []).filter((t) => !dueWords.some((ws) => ws.filter((w) => t.toLowerCase().includes(w)).length >= 2)).slice(0, 5);
    if (!todos.length) { ctx.font = `italic 19px ${SERIF}`; ctx.fillText("Nothing else on the list.", M, y); }
    for (const t of todos) {
      if (y > H - 60) break;
      ctx.lineWidth = 2; ctx.strokeRect(M, y - 14, 15, 15);
      ctx.font = `17px ${SANS}`; ctx.fillText(wrap(ctx, ascii(t), W - 2 * M - 26, 1)[0] || "", M + 26, y);
      y += 32;
    }
  }

  // ---- page 3: right now ----
  function nextAlarm(ed) {
    const keys = ["sun", "mon", "tue", "wed", "thu", "fri", "sat"], now = new Date();
    for (let i = 0; i < 8; i++) {
      const d = new Date(now); d.setDate(now.getDate() + i);
      const v = (ed.alarm || {})[keys[d.getDay()]];
      if (!v || v === "off") continue;
      const [h, m] = v.split(":").map(Number); d.setHours(h, m, 0, 0);
      if (d > now) return d;
    }
    return null;
  }
  const hm = (d) => `${((d.getHours() + 11) % 12) + 1}:${String(d.getMinutes()).padStart(2, "0")}`;
  function now(ctx, ed) {
    const t = new Date();
    statusIcons(ctx, 30);
    if (!BOARD) {
      ctx.font = `bold 96px ${SERIF}`; const tw = ctx.measureText(hm(t)).width;
      ctx.fillText(hm(t), M - 4, 120);
      ctx.font = `bold 26px ${SERIF}`; ctx.fillText(t.getHours() < 12 ? "AM" : "PM", M + tw + 6, 120);
    }
    const al = nextAlarm(ed);
    ctx.textAlign = "right";
    ctx.font = `bold 13px ${SANS}`; ctx.fillText("ALARM", W - M, 72);
    ctx.font = `bold 22px ${SANS}`; ctx.fillText(al ? hm(al) + (al.getHours() < 12 ? " AM" : " PM") : "OFF", W - M, 98);
    ctx.font = `14px ${SANS}`; ctx.fillText(t.toLocaleDateString("en-CA", { weekday: "short", month: "short", day: "numeric" }).toUpperCase(), W - M, 120);
    ctx.textAlign = "left";
    rule(ctx, 142, 3);
    // weather: an hour-by-hour strip, then what to wear
    const w = ed.weather?.hourly ? strip(ed.weather) : SAMPLE.weather;
    label(ctx, "WEATHER  -  " + ascii((ed.weather?.place || "Prince George").split(",")[0]).toUpperCase(), 168); if (!ed.weather) sample(ctx, W - M, 167);
    const hrs = (w.hours || []).slice(0, 6), cw = (W - 2 * M) / Math.max(1, hrs.length);
    ctx.textAlign = "center";
    hrs.forEach((h, i) => {
      const cx = M + cw * i + cw / 2;
      ctx.font = `bold 16px ${SANS}`; ctx.fillText(h.t, cx, 194);
      icon(ctx, h.icon, cx, 222);
      if (h.pop) { ctx.font = `bold 13px ${SANS}`; ctx.fillText(h.pop + "%", cx, 254); }
      ctx.font = h.temp == null ? `bold 15px ${SANS}` : `bold 22px ${SERIF}`;
      ctx.fillText(h.temp == null ? "Sunrise" : `${h.temp}°`, cx, 280);
    });
    ctx.textAlign = "left";
    ctx.font = `italic 18px ${SERIF}`; para(ctx, ascii(w.dress), M, 306, W - 2 * M, 2, 23);
    rule(ctx, 342);
    // what's coming up: shifts, then deadlines
    let y = 368;
    label(ctx, "COMING UP", y); y += 36;
    const sh = ed.shift, items = [];
    if (sh) items.push(["Work", `${ascii(sh.where)}, ${ascii(sh.time)}`]);
    if (ed.shift_tomorrow) items.push(["Tmrw", `${ascii(ed.shift_tomorrow.where)}, ${ascii(ed.shift_tomorrow.time)}`]);
    for (const d of (ed.due || []).slice(0, 7 - items.length)) {
      const m = String(d.when || "").match(/^(\w{3}),?\s+\w+\s+(\d{1,2})/);
      items.push([m ? `${m[1]} ${m[2]}` : "", (d.course ? d.course + ": " : "") + ascii(d.title)]);
    }
    if (!items.length) { ctx.font = `italic 20px ${SERIF}`; ctx.fillText("A clear road ahead.", M, y); return; }
    for (const [when, what] of items) {
      if (y > H - 70) break;
      ctx.font = `bold 17px ${SANS}`; ctx.fillText(when, M, y);
      ctx.font = `17px ${SANS}`; ctx.fillText(wrap(ctx, what, W - 2 * M - 70, 1)[0] || "", M + 70, y);
      y += 40;
    }
  }

  // ---- lying down: the same four pages, laid out for 800 x 480 ----
  function comingUp(ed, n) {
    const items = [];
    if (ed.shift) items.push(["Work", `${ascii(ed.shift.where)}, ${ascii(ed.shift.time)}`]);
    if (ed.shift_tomorrow) items.push(["Tmrw", `${ascii(ed.shift_tomorrow.where)}, ${ascii(ed.shift_tomorrow.time)}`]);
    for (const d of (ed.due || []).slice(0, n - items.length)) {
      const m = String(d.when || "").match(/^(\w{3}),?\s+\w+\s+(\d{1,2})/);
      items.push([m ? `${m[1]} ${m[2]}` : "", (d.course ? d.course + ": " : "") + ascii(d.title)]);
    }
    return items;
  }
  function paperL(ctx, ed) {
    ctx.font = `bold 38px ${SERIF}`; ctx.fillText(ed.edition === "evening" ? "Evening Paper" : "The Paper", M, 52);
    ctx.font = `bold 13px ${SANS}`; ctx.textAlign = "right";
    ctx.fillText(ascii((ed.date || "").toUpperCase()) + (ed.updated ? "   -   PRINTED " + ascii(ed.updated).toUpperCase() : ""), W - M, 50); ctx.textAlign = "left";
    rule(ctx, 64, 3); rule(ctx, 70);
    const col = 470;
    ctx.font = `bold 26px ${SERIF}`; let y = para(ctx, ascii(ed.headline || "No edition yet"), M, 106, col, 2, 30);
    ctx.font = `18px ${SERIF}`; para(ctx, ascii(ed.summary), M, y + 14, col, Math.floor((H - 60 - y - 14) / 25), 25);
    vrule(ctx, 514, 84, H - 48);
    const x = 532, w = W - M - x;
    const known = "shift" in ed, sh = known ? ed.shift : SAMPLE.shift;
    label(ctx, ed.edition === "evening" ? "WORK TOMORROW" : "WORK TODAY", 100, x); if (!known) sample(ctx, W - M, 99);
    if (sh) { ctx.font = `bold 19px ${SERIF}`; ctx.fillText(ascii(sh.where), x, 128); ctx.font = `16px ${SANS}`; ctx.fillText(ascii(sh.time), x, 150); }
    else { ctx.font = `italic 19px ${SERIF}`; ctx.fillText("No shift. The day is yours.", x, 128); }
    const top = sh ? 172 : 150;
    rule(ctx, top, 2, x);
    const d = ed.daily || SAMPLE.daily;
    label(ctx, ascii(d.kind), top + 26, x); if (!ed.daily || d.sample) sample(ctx, W - M, top + 25);
    if (d.art) {
      const h = Math.round(w * 110 / 436);
      pics.push({ box: [x, top + 38, w, h], img: artCache.get(d.art) });
      ctx.lineWidth = 1; ctx.strokeRect(x - 0.5, top + 37.5, w + 1, h + 1);
      ctx.font = `bold italic 17px ${SERIF}`; let yy = para(ctx, ascii(d.title), x, top + 62 + h, w, 2, 22);
      ctx.font = `14px ${SANS}`; para(ctx, ascii(d.text), x, yy, w, 2, 18);
      return;
    }
    ctx.font = `bold italic 30px ${SERIF}`; ctx.fillText(ascii(d.title), x, top + 66);
    ctx.font = `italic 17px ${SERIF}`; const yy = para(ctx, ascii(d.text), x, top + 96, w, d.prev_answer ? 4 : 6, 23);
    if (d.prev_answer) { ctx.font = `bold 13px ${SANS}`; para(ctx, "Yesterday's riddle: " + ascii(d.prev_answer), x, yy + 6, w, 2, 17); }
  }
  function workL(ctx, ed) {
    ctx.font = `bold 34px ${SERIF}`; ctx.fillText("Today's work", M, 50);
    rule(ctx, 64, 3); rule(ctx, 70);
    if (ed.light) {
      ctx.font = `bold italic 40px ${SERIF}`; ctx.fillText("Day off.", M, 170);
      ctx.font = `italic 21px ${SERIF}`; para(ctx, "No emails, no deadlines, no list. Everything will still be here tomorrow.", M, 220, W - 2 * M, 3, 30);
      return;
    }
    const cw = 236, xs = [M, 282, 542], bottom = H - 56;
    ["IMPORTANT", "DUE THIS WEEK", "TO DO"].forEach((t, i) => { label(ctx, t, 98, xs[i]); if (i) vrule(ctx, xs[i] - 14, 84, H - 48); });
    let y = 126;
    const mails = (ed.emails || []);
    if (!mails.length) { ctx.font = `italic 17px ${SERIF}`; ctx.fillText("Nothing waiting on you.", xs[0], y); }
    for (const e of mails) {
      if (y > bottom - 30) break;
      ctx.font = `bold 17px ${SERIF}`; y = para(ctx, ascii(e.subject), xs[0], y, cw, 2, 20);
      ctx.font = `14px ${SANS}`; y = para(ctx, ascii(e.from) + (e.why ? " - " + ascii(e.why) : ""), xs[0], y, cw, 2, 18) + 16;
    }
    y = 126;
    const due = ed.due || [];
    if (!due.length) { ctx.font = `italic 17px ${SERIF}`; ctx.fillText("Nothing due. Enjoy it.", xs[1], y); }
    for (const d of due) {
      if (y > bottom - 30) break;
      ctx.font = `bold 13px ${SANS}`; ctx.fillText(wrap(ctx, ascii(d.when).toUpperCase(), cw, 1)[0] || "", xs[1], y);
      ctx.font = `16px ${SERIF}`; y = para(ctx, (d.course ? ascii(d.course) + ": " : "") + ascii(d.title), xs[1], y + 19, cw, 2, 19) + 12;
    }
    y = 126;
    const dueWords = (ed.due || []).map((d) => String(d.title).toLowerCase().split(/\W+/).filter((w) => w.length > 4));
    const todos = (ed.todos || []).filter((t) => !dueWords.some((ws) => ws.filter((w) => t.toLowerCase().includes(w)).length >= 2));
    if (!todos.length) { ctx.font = `italic 17px ${SERIF}`; ctx.fillText("Nothing else on the list.", xs[2], y); }
    for (const t of todos) {
      if (y > bottom - 20) break;
      ctx.lineWidth = 2; ctx.strokeRect(xs[2], y - 13, 14, 14);
      ctx.font = `15px ${SANS}`; y = para(ctx, ascii(t), xs[2] + 24, y, cw - 24, 2, 18) + 14;
    }
  }
  function nowL(ctx, ed) {
    const t = new Date();
    if (!BOARD) {
      ctx.font = `bold 120px ${SERIF}`; const tw = ctx.measureText(hm(t)).width; ctx.fillText(hm(t), M - 4, 140);
      ctx.font = `bold 30px ${SERIF}`; ctx.fillText(t.getHours() < 12 ? "AM" : "PM", M + tw + 4, 140);
    }
    const al = nextAlarm(ed);
    ctx.font = `bold 13px ${SANS}`; ctx.fillText("ALARM", M, 182);
    ctx.font = `bold 22px ${SANS}`; ctx.fillText(al ? hm(al) + (al.getHours() < 12 ? " AM" : " PM") : "OFF", M + 60, 184);
    ctx.font = `14px ${SANS}`; ctx.fillText(t.toLocaleDateString("en-CA", { weekday: "short", month: "short", day: "numeric" }).toUpperCase(), M + 180, 183);
    vrule(ctx, 372, 30, 222);
    const x = 392, w = ed.weather?.hourly ? strip(ed.weather) : SAMPLE.weather;
    label(ctx, "WEATHER  -  " + ascii((ed.weather?.place || "Prince George").split(",")[0]).toUpperCase(), 48, x); if (!ed.weather) sample(ctx, W - M, 47);
    const hrs = (w.hours || []).slice(0, 6), cw = (W - M - x) / Math.max(1, hrs.length);
    ctx.textAlign = "center";
    hrs.forEach((h, i) => {
      const cx = x + cw * i + cw / 2;
      ctx.font = `bold 15px ${SANS}`; ctx.fillText(h.t, cx, 76);
      icon(ctx, h.icon, cx, 102);
      if (h.pop) { ctx.font = `bold 12px ${SANS}`; ctx.fillText(h.pop + "%", cx, 134); }
      ctx.font = h.temp == null ? `bold 14px ${SANS}` : `bold 21px ${SERIF}`;
      ctx.fillText(h.temp == null ? "Sunrise" : `${h.temp}°`, cx, 158);
    });
    ctx.textAlign = "left";
    ctx.font = `italic 17px ${SERIF}`; para(ctx, ascii(w.dress), x, 188, W - M - x, 2, 22);
    rule(ctx, 230, 2);
    label(ctx, "COMING UP", 256);
    const items = comingUp(ed, 6);
    if (!items.length) { ctx.font = `italic 19px ${SERIF}`; ctx.fillText("A clear road ahead.", M, 290); return; }
    items.forEach(([when, what], i) => {
      const xx = M + (i % 2) * 388, yy = 290 + (i >> 1) * 44;
      ctx.font = `bold 15px ${SANS}`; ctx.fillText(when, xx, yy);
      ctx.font = `15px ${SANS}`; ctx.fillText(wrap(ctx, what, 310, 1)[0] || "", xx + 62, yy);
    });
  }

  // ---- the home screen: a grid of apps, like a phone ----
  function homeLayout() {
    const cols = LAND ? 5 : 3, rows = LAND ? 3 : 5, top = LAND ? 34 : 40, bottom = H - (LAND ? 40 : 46);
    const cw = (W - 2 * M) / cols, ch = (bottom - top) / rows, cells = [];
    for (let r = 0; r < rows; r++) for (let c = 0; c < cols; c++) cells.push({ x: Math.round(M + c * cw), y: Math.round(top + r * ch), w: Math.round(cw), h: Math.round(ch), page: GRID[r * cols + c] ?? -1 });
    return cells;
  }
  function appIcon(ctx, page, cx, cy) {
    ctx.save(); ctx.lineWidth = 2.5; ctx.lineCap = "round"; ctx.lineJoin = "round";
    const L = (x1, y1, x2, y2) => { ctx.beginPath(); ctx.moveTo(cx + x1, cy + y1); ctx.lineTo(cx + x2, cy + y2); ctx.stroke(); };
    const box = (x, y, w, h) => ctx.strokeRect(cx + x, cy + y, w, h);
    switch (page) {
      case 0: box(-22, -18, 44, 36); ctx.fillRect(cx - 17, cy - 13, 34, 6); L(-16, 0, -2, 0); L(-16, 7, -2, 7); L(-16, 13, -2, 13); box(3, -1, 13, 14); break; // the paper
      case 1: for (let k = 0; k < 3; k++) { box(-20, -16 + k * 12, 8, 8); L(-6, -12 + k * 12, 20, -12 + k * 12); } L(-18, -12, -16, -10); L(-16, -10, -12, -15); break; // work
      case 2: ctx.beginPath(); ctx.arc(cx, cy, 20, 0, 7); ctx.stroke(); L(0, 0, 0, -12); L(0, 0, 9, 5); break; // clock
      case 3: ctx.beginPath(); ctx.ellipse(cx - 10, cy + 12, 7, 5, -0.3, 0, 7); ctx.fill(); ctx.beginPath(); ctx.ellipse(cx + 12, cy + 7, 7, 5, -0.3, 0, 7); ctx.fill(); L(-4, 11, -4, -16); L(18, 6, 18, -21); L(-4, -16, 18, -21); L(-4, -9, 18, -14); break; // music
      case 4: ctx.beginPath(); ctx.arc(cx, cy, 20, 0, 7); ctx.stroke(); ctx.beginPath(); ctx.arc(cx, cy, 13, 0, 7); ctx.stroke(); ctx.beginPath(); ctx.arc(cx, cy, 4, 0, 7); ctx.fill(); break; // reach: the round clock
      case 5: icon(ctx, "cloud", cx, cy + 2); break; // weather
      case 6: ctx.beginPath(); for (let k = 0; k < 8; k++) { const a = k * Math.PI / 4, r = k % 2 ? 7 : 20; ctx.lineTo(cx + Math.cos(a) * r, cy + Math.sin(a) * r); } ctx.closePath(); ctx.stroke(); break; // daily corner: a star
      case 7: box(-22, -15, 44, 30); L(-22, -15, 0, 3); L(22, -15, 0, 3); break; // emails
      case 8: box(-22, -17, 44, 34); box(-17, -12, 34, 24); L(-15, 9, -5, -2); L(-5, -2, 3, 6); L(3, 6, 8, 1); L(8, 1, 15, 9); break; // art: a frame
      case 9: box(-14, -20, 28, 40); ctx.beginPath(); ctx.arc(cx, cy, 7, 0, 7); ctx.stroke(); break; // tarot
      case 10: ctx.beginPath(); ctx.arc(cx, cy + 2, 17, 0, 7); ctx.stroke(); L(0, 2, 0, -8); L(-17, -16, -9, -22); L(17, -16, 9, -22); break; // alarm
    }
    ctx.restore();
  }
  function home(ctx, ed) {
    ctx.font = `bold 14px ${SANS}`; ctx.fillText(ascii((ed.date || "").toUpperCase()), M, 24);
    const cells = homeLayout();
    cells.forEach((c, i) => {
      if (c.page < 0) return;
      const sel = !BOARD && ed.home_sel === i;
      if (sel) { ctx.fillRect(c.x + 3, c.y + 3, c.w - 6, c.h - 6); ctx.fillStyle = "#fff"; ctx.strokeStyle = "#fff"; }
      appIcon(ctx, c.page, c.x + c.w / 2, c.y + c.h / 2 - 12);
      ctx.textAlign = "center"; ctx.font = `bold 16px ${SANS}`; ctx.fillText(PAGES[c.page], c.x + c.w / 2, c.y + c.h / 2 + 34); ctx.textAlign = "left";
      if (sel) { ctx.fillStyle = "#000"; ctx.strokeStyle = "#000"; }
    });
  }
  // ---- Weather: the day at a glance, then the next 24 hours ----
  function weather(ctx, ed) {
    const wx = ed.weather;
    head(ctx, "Weather", ascii((wx?.place || "Prince George").toUpperCase()));
    if (!wx?.hourly) { ctx.font = `italic 20px ${SERIF}`; ctx.fillText("No forecast in today's paper.", M, 140); if (!BOARD) sample(ctx, W - M, 34); return; }
    const now = strip({ ...wx, hours: 1 }).hours[0] || {}, u = wx.units === "F" ? "F" : "C";
    const sky = { sun: "Clear", night: "Clear night", cloud: "Cloudy", rain: "Rain", snow: "Snow", sunrise: "Clear" }[now.icon] || "";
    const top = LAND ? 100 : 118;
    ctx.font = `bold ${LAND ? 84 : 96}px ${SERIF}`; ctx.fillText(`${now.temp ?? "--"}°`, M - 4, top + (LAND ? 74 : 86));
    const tx = LAND ? 250 : 250;
    icon(ctx, now.icon || "cloud", tx + 24, top + 28);
    ctx.font = `bold 22px ${SERIF}`; ctx.fillText(sky, tx + 60, top + 36);
    ctx.font = `17px ${SANS}`; ctx.fillText(`High ${wx.hi}°   Low ${wx.lo}°`, tx, top + 66);
    const t12 = (x) => x ? new Date(x + ":00-07:00").toLocaleTimeString("en-US", { timeZone: "America/Vancouver", hour: "numeric", minute: "2-digit" }) : "";
    if (LAND) ctx.fillText(`Sunrise ${t12(wx.sunrise?.[0])}   Sunset ${t12(wx.sunset?.[0])}`, tx, top + 90);
    else { ctx.fillText(`Sunrise ${t12(wx.sunrise?.[0])}`, tx, top + 90); ctx.fillText(`Sunset ${t12(wx.sunset?.[0])}`, tx, top + 114); }
    const hrs = strip({ ...wx, hours: 12 }).hours, perRow = 6, y0 = top + (LAND ? 120 : 170);
    rule(ctx, y0 - 22);
    const cw = (W - 2 * M) / perRow;
    ctx.textAlign = "center";
    hrs.forEach((h, i) => {
      const cx = M + cw * (i % perRow) + cw / 2, yy = y0 + Math.floor(i / perRow) * (LAND ? 104 : 128);
      if (LAND && i >= perRow) return; // lying down: one row
      ctx.font = `bold 15px ${SANS}`; ctx.fillText(h.t, cx, yy);
      icon(ctx, h.icon, cx, yy + 28);
      if (h.pop) { ctx.font = `bold 12px ${SANS}`; ctx.fillText(h.pop + "%", cx, yy + 60); }
      ctx.font = h.temp == null ? `bold 14px ${SANS}` : `bold 21px ${SERIF}`;
      ctx.fillText(h.temp == null ? "Sunrise" : `${h.temp}°`, cx, yy + 86);
    });
    ctx.textAlign = "left";
    const dy = y0 + (LAND ? 112 : 262);
    rule(ctx, dy - 18);
    ctx.font = `italic ${LAND ? 19 : 22}px ${SERIF}`; para(ctx, ascii(wx.dress || ""), M, dy + 10, W - 2 * M, 4, LAND ? 25 : 30);
  }
  // ---- Daily corner and Emails: the paper's full versions, as apps ----
  function dailyApp(ctx, ed) { DETAILS[0](ed)[1](ctx); }
  function emailsApp(ctx, ed) { DETAILS[1](ed.light ? { ...ed, light: false } : ed)[0](ctx); }
  // ---- View art: a few paintings, one a page, as big as the page allows ----
  function galleryOf(ed) { return ed.gallery && ed.gallery.length ? ed.gallery : ed.daily?.art ? [{ title: ed.daily.title, text: ed.daily.text, art: ed.daily.art }] : [{ title: "The Great Wave off Kanagawa", text: "Katsushika Hokusai, c. 1831", art: null, sample: true }]; }
  function painting(ctx, a) {
    const img = a.art ? artCache.get(a.art) : null;
    const maxW = W - 2 * M, maxH = H - (LAND ? 120 : 190), top = LAND ? 20 : 40;
    let w = maxW, h = img ? maxW * img.height / img.width : maxW * 0.7;
    if (h > maxH) { h = maxH; w = img ? h * img.width / img.height : maxW; }
    const x = (W - w) / 2;
    pics.push({ box: [x, top, w, h], img, contain: true });
    ctx.lineWidth = 1; ctx.strokeRect(x - 0.5, top - 0.5, w + 1, h + 1);
    ctx.textAlign = "center";
    ctx.font = `bold italic 22px ${SERIF}`; ctx.fillText(wrap(ctx, ascii(a.title), W - 2 * M, 1)[0] || "", W / 2, top + h + 34);
    ctx.font = `16px ${SANS}`; ctx.fillText(wrap(ctx, ascii(a.text || ""), W - 2 * M, 1)[0] || "", W / 2, top + h + 58);
    ctx.textAlign = "left";
    if (a.sample && !BOARD) sample(ctx, W - M, 30);
  }
  function artApp(ctx, ed) { painting(ctx, galleryOf(ed)[0]); }

  // ---- Tarot and Alarm: the board fills these in itself; here are their frames and where things go ----
  const appLayout = () => LAND ? {
    tarot: { img: [48, 22, 236, 404], head: 70, cx: 300 + (W - M - 300) / 2, name: 160, cap: 200, lh: 26, lines: 7, max: W - M - 300 - 10 },
    alarm: { head: 46, hint: 88, top: 98, rowH: 47, base: 32, x: M, right: W - M },
  } : {
    tarot: { img: [120, 96, 240, 410], head: 56, cx: W / 2, name: 560, cap: 598, lh: 26, lines: 4, max: W - 2 * M },
    alarm: { head: 56, hint: 112, top: 134, rowH: 84, base: 52, x: M, right: W - M },
  };
  function header(ctx, t, L) {
    if (LAND && L.cx) { ctx.font = `bold 34px ${SERIF}`; ctx.textAlign = "center"; ctx.fillText(t, L.cx, L.head); ctx.textAlign = "left"; rule(ctx, L.head + 14, 2, L.cx - L.max / 2); }
    else { ctx.font = `bold 36px ${SERIF}`; ctx.fillText(t, M, L.head); rule(ctx, L.head + 16, 3); rule(ctx, L.head + 22); }
  }
  function tarot(ctx, ed) {
    const L = appLayout().tarot;
    header(ctx, "Tarot", L);
    if (BOARD) return;                                 // the board deals the card itself
    const c = ed.tarot || { name: "The Star", meaning: "Hope after a rough patch. Things get lighter.", sample: true };
    const [x, y, w, h] = L.img;
    ctx.lineWidth = 1; ctx.strokeRect(x - 0.5, y - 0.5, w + 1, h + 1);
    pics.push({ box: [x, y, w, h], img: c.art ? artCache.get(c.art) : null });
    if (c.sample) sample(ctx, W - M, 30);
    ctx.textAlign = "center";
    ctx.font = `bold 30px ${SERIF}`; ctx.fillText(ascii(c.name), L.cx, L.name);
    ctx.font = `20px ${SANS}`; wrap(ctx, ascii(c.meaning), L.max, L.lines).forEach((l, i) => ctx.fillText(l, L.cx, L.cap + i * L.lh));
    ctx.textAlign = "left";
  }
  const DAYS7 = [["mon", "Monday"], ["tue", "Tuesday"], ["wed", "Wednesday"], ["thu", "Thursday"], ["fri", "Friday"], ["sat", "Saturday"], ["sun", "Sunday"]];
  const t12 = (v) => { if (!v || v === "off") return "Off"; const [h, m] = v.split(":").map(Number); return `${((h + 11) % 12) + 1}:${String(m).padStart(2, "0")} ${h < 12 ? "AM" : "PM"}`; };
  function alarmApp(ctx, ed) {
    const L = appLayout().alarm;
    header(ctx, "Alarm", L);
    ctx.font = `16px ${SANS}`; ctx.fillText("Turn to choose a day. Press to change it.", M, L.hint);
    if (BOARD) return;                                 // the board writes the days and times itself
    const days = ed.alarm || {};
    DAYS7.forEach(([k, name], i) => {
      const y = L.top + i * L.rowH;
      if (i) rule(ctx, y);
      ctx.font = `20px ${SANS}`; ctx.fillText(name, L.x, y + L.base);
      ctx.font = `bold 30px ${SERIF}`; ctx.textAlign = "right"; ctx.fillText(t12(days[k]), L.right, y + L.base); ctx.textAlign = "left";
    });
  }

  // ---- page 5: Reach. Pictures people send from joban.me (once Joban approves them) ----
  let REACH;
  const reachLayout = () => (REACH = LAND
    ? { pic: [22, 28, 400], head: 84, cx: 444 + (W - M - 444) / 2, name: 150, lh: 26, max: W - M - 444 - 10, cap: 184 }
    : { pic: [20, 96, 440], head: 56, cx: W / 2, name: 590, lh: 26, max: W - 2 * M, cap: 624 });
  function reach(ctx, ed) {
    reachLayout();
    const r = ed.reach || (BOARD ? null : { name: "Sam", caption: "Saw this and thought of you", sample: true });
    const [px, py, S] = REACH.pic;
    if (LAND) { ctx.font = `bold 34px ${SERIF}`; ctx.textAlign = "center"; ctx.fillText("Reach", REACH.cx, REACH.head); ctx.textAlign = "left"; rule(ctx, REACH.head + 14, 2, 444); }
    else { ctx.font = `bold 36px ${SERIF}`; ctx.fillText("Reach", M, REACH.head); rule(ctx, 72, 3); rule(ctx, 78); }
    if (!r) {
      ctx.textAlign = "center";
      ctx.font = `bold italic 28px ${SERIF}`; ctx.fillText("No pictures yet.", REACH.cx, LAND ? 230 : 330);
      ctx.font = `16px ${SANS}`; wrap(ctx, "When someone sends one from joban.me and you approve it, it shows up here.", LAND ? REACH.max : W - 2 * M - 40, 3)
        .forEach((l, i) => ctx.fillText(l, REACH.cx, (LAND ? 266 : 366) + i * 22));
      ctx.textAlign = "left";
      return;
    }
    ctx.lineWidth = 1; ctx.strokeRect(px - 0.5, py - 0.5, S + 1, S + 1);
    if (r.src) pics.push({ box: [px, py, S, S], img: r.img || null });
    else if (r.sample) pics.push({ box: [px, py, S, S], img: null });
    if (r.sample && !BOARD) sample(ctx, W - M, LAND ? 30 : 30);
    ctx.textAlign = "center";
    ctx.font = `bold 30px ${SERIF}`; ctx.fillText(wrap(ctx, "From " + ascii(r.name), REACH.max, 1)[0] || "", REACH.cx, REACH.name);
    ctx.font = `20px ${SANS}`; wrap(ctx, ascii(r.caption || ""), REACH.max, LAND ? 8 : 3).forEach((l, i) => ctx.fillText(l, REACH.cx, REACH.cap + i * REACH.lh));
    ctx.textAlign = "left";
  }
  // the Reach page's frame and where things go, for the board to fill in itself
  function reachKit(o) {
    const c = document.createElement("canvas");
    draw(c, { board_render: true, orientation: o, reach: { name: "", caption: "" } }, 4, null);
    const ctx = c.getContext("2d"), [px, py, S] = REACH.pic;
    ctx.fillStyle = "#fff"; // no name or caption here: the board writes them
    if (LAND) ctx.fillRect(444, REACH.name - 34, W - M - 444, H - 44 - (REACH.name - 34));
    else ctx.fillRect(0, REACH.name - 34, W, H - 44 - (REACH.name - 34));
    ctx.fillRect(px, py, S, S);
    return { w: W, h: H, pic: REACH.pic, frame: bits(ctx, 0, 0, W, H), cx: REACH.cx, name: REACH.name, cap: REACH.cap, lh: REACH.lh, max: REACH.max, lines: LAND ? 8 : 3 };
  }

  // ---- page 4: music. The album takes the whole top of the page; turn = skip, press = like, hold = back to the paper ----
  // where things go on the Music page; artist and heart follow the title's last line
  let MUSIC;
  const musicLayout = () => (MUSIC = LAND
    ? { art: [0, 0, 480], bar: { x: 504, y: 262, w: W - M - 504, h: 6, times: 288 }, song: 120, lh: 36, artistGap: 40, heartGap: 170, cx: 504 + (W - M - 504) / 2, max: W - M - 504 }
    : { art: [0, 30, W], bar: { x: M, y: 528, w: W - 2 * M, h: 6, times: 554 }, song: 600, lh: 36, artistGap: 38, heartGap: 48, cx: W / 2, max: W - 2 * M }); // a 30px strip on top for the time and battery
  const mmss = (ms) => { const s = Math.max(0, Math.round((ms || 0) / 1000)); return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, "0")}`; };
  // the time bar: a thin track, the played part solid, times underneath
  function timeBar(ctx, progress, duration) {
    const b = MUSIC.bar, f = duration ? Math.max(0, Math.min(1, progress / duration)) : 0;
    ctx.lineWidth = 1.5; ctx.strokeRect(b.x + 0.5, b.y + 0.5, b.w - 1, b.h - 1);
    ctx.fillRect(b.x, b.y, Math.round(b.w * f), b.h);
    ctx.font = `bold 14px ${SANS}`; ctx.fillText(mmss(progress), b.x, b.times);
    ctx.textAlign = "right"; ctx.fillText(mmss(duration), b.x + b.w, b.times); ctx.textAlign = "left";
  }
  function music(ctx, ed) {
    musicLayout();
    const p = ed.playing || (BOARD ? null : SAMPLE.playing);
    if (!p) {
      ctx.textAlign = "center";
      ctx.font = `bold italic 34px ${SERIF}`; ctx.fillText("Nothing playing.", W / 2, H * 0.45);
      ctx.font = `17px ${SANS}`; ctx.fillText("Put something on in Spotify and it shows up here.", W / 2, H * 0.45 + 40);
      ctx.textAlign = "left";
      return;
    }
    const [ax, ay, S] = MUSIC.art;
    pics.push({ box: [ax, ay, S, S], img: p.art ? artCache.get(p.art) : null });
    if (!BOARD || p.song) timeBar(ctx, p.progress ?? 83000, p.duration ?? 245000);
    if (!ed.playing) sample(ctx, W - M, MUSIC.bar.times + 16);
    ctx.textAlign = "center";
    ctx.font = `bold 30px ${SERIF}`;
    const lines = wrap(ctx, ascii(p.song), MUSIC.max, 2);
    lines.forEach((l, i) => ctx.fillText(l, MUSIC.cx, MUSIC.song + i * MUSIC.lh));
    const ay2 = MUSIC.song + Math.max(0, lines.length - 1) * MUSIC.lh + MUSIC.artistGap;
    ctx.font = `20px ${SANS}`; ctx.fillText(wrap(ctx, ascii(p.artist), MUSIC.max, 1)[0] || "", MUSIC.cx, ay2);
    ctx.textAlign = "left";
    if (!BOARD || p.song) heart(ctx, MUSIC.cx, ay2 + MUSIC.heartGap, p.liked);
  }
  // the hour-by-hour strip from the paper's forecast: now, then every 2 hours, with sunrise slotted in
  function strip(wx) {
    const now = new Date(), stamp = (d) => d.toLocaleString("sv-SE", { timeZone: "America/Vancouver" }).slice(0, 13); // "YYYY-MM-DD HH"
    const at = new Map(wx.hourly.map((h) => [h.t.slice(0, 13).replace("T", " "), h]));
    const kind = (h) => { const c = h.code; return c <= 1 ? (h.day ? "sun" : "night") : c <= 48 ? "cloud" : c <= 67 || (c >= 80 && c <= 82) || c >= 95 ? "rain" : c <= 77 || c === 85 || c === 86 ? "snow" : "cloud"; };
    const lbl = (d) => { const h = Number(d.toLocaleString("en-US", { timeZone: "America/Vancouver", hour: "numeric", hour12: false })) % 24; return `${((h + 11) % 12) + 1}${h < 12 ? "AM" : "PM"}`; };
    const n = wx.hours || 6, out = [];
    for (let i = 0; out.length < n && i < 30; i += 2) {
      const d = new Date(now.getTime() + i * 3600000), h = at.get(stamp(d));
      if (!h) continue;
      out.push({ t: i === 0 ? "Now" : lbl(d), icon: kind(h), temp: h.temp, pop: h.pop >= 10 ? h.pop : 0, when: d });
    }
    const sr = (wx.sunrise || []).map((x) => new Date(x + ":00-07:00")).find((d) => d > now && out.length && d < out[out.length - 1].when);
    if (sr) { // swap the slot nearest sunrise for a sunrise marker
      let k = 1; for (let j = 1; j < out.length; j++) if (Math.abs(out[j].when - sr) < Math.abs(out[k].when - sr)) k = j;
      out[k] = { t: sr.toLocaleTimeString("en-US", { timeZone: "America/Vancouver", hour: "numeric", minute: "2-digit", hour12: true }).replace(/ [AP]M/, ""), icon: "sunrise", temp: null };
    }
    return { hours: out, dress: wx.dress || "" };
  }
  // weather icons, drawn in solid black so they read on e-ink
  function cloud(ctx, x, y, k = 1) {
    ctx.beginPath();
    ctx.arc(x - 8 * k, y + 2 * k, 7 * k, 0, Math.PI * 2); ctx.arc(x + 1 * k, y - 4 * k, 9 * k, 0, Math.PI * 2); ctx.arc(x + 10 * k, y + 2 * k, 7 * k, 0, Math.PI * 2);
    ctx.rect(x - 8 * k, y + 2 * k, 18 * k, 7 * k); ctx.fill();
  }
  function sunAt(ctx, x, y, r, rays) {
    ctx.beginPath(); ctx.arc(x, y, r, 0, Math.PI * 2); ctx.fill();
    ctx.lineWidth = 2;
    for (let i = 0; i < rays; i++) { const a = (i / rays) * Math.PI * 2; ctx.beginPath(); ctx.moveTo(x + Math.cos(a) * (r + 3), y + Math.sin(a) * (r + 3)); ctx.lineTo(x + Math.cos(a) * (r + 7), y + Math.sin(a) * (r + 7)); ctx.stroke(); }
  }
  function icon(ctx, kind, x, y) {
    if (kind === "sun") return sunAt(ctx, x, y, 8, 8);
    if (kind === "sunrise") {
      ctx.save(); ctx.beginPath(); ctx.rect(x - 20, y - 20, 40, 22); ctx.clip(); sunAt(ctx, x, y + 2, 8, 10); ctx.restore();
      ctx.fillRect(x - 16, y + 4, 32, 2);
      ctx.lineWidth = 2; ctx.beginPath(); ctx.moveTo(x, y - 6); ctx.lineTo(x, y - 18); ctx.moveTo(x - 4, y - 14); ctx.lineTo(x, y - 18); ctx.lineTo(x + 4, y - 14); ctx.stroke();
      return;
    }
    if (kind === "night") { // moon peeking over a cloud
      ctx.beginPath(); ctx.arc(x + 8, y - 8, 7, 0, Math.PI * 2); ctx.fill();
      ctx.fillStyle = "#fff"; ctx.beginPath(); ctx.arc(x + 11, y - 11, 6, 0, Math.PI * 2); ctx.fill(); ctx.fillStyle = "#000";
      return cloud(ctx, x - 2, y + 2, 0.9);
    }
    cloud(ctx, x, y - 2);
    if (kind === "rain") { ctx.lineWidth = 2; for (const dx of [-7, 0, 7]) { ctx.beginPath(); ctx.moveTo(x + dx, y + 11); ctx.lineTo(x + dx - 3, y + 18); ctx.stroke(); } }
    if (kind === "snow") for (const dx of [-7, 0, 7]) { ctx.beginPath(); ctx.arc(x + dx, y + 15, 2, 0, Math.PI * 2); ctx.fill(); }
  }
  function heart(ctx, x, y, filled) {
    ctx.beginPath(); ctx.moveTo(x, y + 14);
    ctx.bezierCurveTo(x - 20, y + 2, x - 12, y - 10, x, y - 2);
    ctx.bezierCurveTo(x + 12, y - 10, x + 20, y + 2, x, y + 14);
    ctx.lineWidth = 2; if (filled) ctx.fill(); else ctx.stroke();
  }
  // a stand-in cover, until Spotify is wired up: soft shapes that show off the grey dithering
  function sampleArt(ctx, [x, y, s, hh]) {
    if (hh && hh < s) { ctx.fillStyle = "#bbb"; ctx.fillRect(x, y, s, hh); ctx.fillStyle = "#000"; return; } // art still loading
    const g = ctx.createLinearGradient(x, y, x + s, y + s); g.addColorStop(0, "#d8d8d8"); g.addColorStop(1, "#3a3a3a");
    ctx.fillStyle = g; ctx.fillRect(x, y, s, s);
    const r = ctx.createRadialGradient(x + s * .62, y + s * .4, 4, x + s * .62, y + s * .4, s * .34); r.addColorStop(0, "#fff"); r.addColorStop(1, "#555");
    ctx.fillStyle = r; ctx.beginPath(); ctx.arc(x + s * .62, y + s * .4, s * .3, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#111"; ctx.fillRect(x, y + s * .78, s, s * .22);
    ctx.fillStyle = "#000";
  }

  // pictures are loaded once and kept; the page redraws when one arrives
  const artCache = new Map();
  let pics = [];
  function loadArt(url, onload) {
    if (!url || artCache.has(url)) return;
    const img = new Image(); img.crossOrigin = "anonymous";
    artCache.set(url, null);
    img.onload = () => { artCache.set(url, img); onload(); };
    img.onerror = () => artCache.delete(url);
    // museum pictures come through Bernard so the page is allowed to dither them
    img.src = window.EINK_PROXY && /^https:\/\/www\.artic\.edu\//.test(url) ? window.EINK_PROXY + encodeURIComponent(url) : url;
  }
  // draw a page, then make it look like the panel: pure black/white text, 4-grey dithered pictures
  let ed0 = {};
  function draw(canvas, ed, page, sub) {
    BOARD = !!(ed && ed.board_render); ed0 = ed || {}; orient(ed0.orientation);
    const ctx = canvas.getContext("2d");
    canvas.width = W; canvas.height = H;
    ctx.fillStyle = "#fff"; ctx.fillRect(0, 0, W, H); ctx.fillStyle = "#000"; ctx.strokeStyle = "#000"; ctx.textBaseline = "alphabetic";
    ed = ed || {};
    pics = [];
    const views = DETAILS[page] ? DETAILS[page](ed) : null;
    if (sub != null && views) { sub = Math.min(sub, views.length - 1); views[sub](ctx); footer(ctx, page, sub); }
    else { ({ 0: LAND ? paperL : paper, 1: LAND ? workL : work, 2: LAND ? nowL : now, 3: music, 4: reach, 5: weather, 6: dailyApp, 7: emailsApp, 8: artApp, 9: tarot, 10: alarmApp, 11: home }[page] || home)(ctx, ed); footer(ctx, page); }
    for (const { box: [x, y, w, h], img, contain } of pics) {
      if (!img) { sampleArt(ctx, [x, y, w, h]); continue; }
      if (contain) { ctx.drawImage(img, x, y, w, h); continue; } // the whole picture
      const s = Math.max(w / img.width, h / img.height), sw = w / s, sh = h / s; // cover, centred
      ctx.drawImage(img, (img.width - sw) / 2, (img.height - sh) / 2, sw, sh, x, y, w, h);
    }
    const art = pics.map((p) => p.box);
    let img;
    try { img = ctx.getImageData(0, 0, W, H); } catch { return; } // a picture without permission to read: show it undithered
    const p = img.data;
    const inArt = (x, y) => art.some(([ax, ay, s, hh]) => x >= ax && x < ax + s && y >= ay && y < ay + (hh || s));
    const lum = new Float32Array(W * H);
    for (let i = 0; i < W * H; i++) lum[i] = p[i * 4] * 0.3 + p[i * 4 + 1] * 0.59 + p[i * 4 + 2] * 0.11;
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
      const i = y * W + x; let v;
      if (inArt(x, y)) { // Floyd-Steinberg to the panel's 4 greys
        const old = lum[i]; v = Math.max(0, Math.min(255, Math.round(old / 85) * 85)); const e = old - v;
        if (x + 1 < W) lum[i + 1] += e * 7 / 16;
        if (y + 1 < H) { if (x) lum[i + W - 1] += e * 3 / 16; lum[i + W] += e * 5 / 16; if (x + 1 < W) lum[i + W + 1] += e / 16; }
      } else v = lum[i] < 190 ? 0 : 255;
      p[i * 4] = p[i * 4 + 1] = p[i * 4 + 2] = v; p[i * 4 + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
  }
  const fontsReady = document.fonts ? Promise.all([
    "bold 40px Literata", "20px Literata", "italic 18px Literata", "bold italic 34px Literata", "17px \"Atkinson Hyperlegible\"", "bold 14px \"Atkinson Hyperlegible\"",
  ].map((f) => document.fonts.load(f))).catch(() => {}) : Promise.resolve();
  // the e-ink full refresh: a black flash, then the new page
  function refresh(canvas, ed, page, flash, sub) {
    for (const url of [ed && ed.daily && ed.daily.art, ed && ed.playing && ed.playing.art, ed && ed.tarot && ed.tarot.art, ...((ed && ed.gallery) || []).map((a) => a.art)]) loadArt(url, () => draw(canvas, ed, page, sub));
    if (!flash) { draw(canvas, ed, page, sub); fontsReady.then(() => draw(canvas, ed, page, sub)); return; }
    const ctx = canvas.getContext("2d");
    ctx.fillStyle = "#000"; ctx.fillRect(0, 0, W, H);
    setTimeout(() => { ctx.fillStyle = "#fff"; ctx.fillRect(0, 0, W, H); }, 180);
    setTimeout(() => fontsReady.then(() => draw(canvas, ed, page, sub)), 380);
  }
  async function previewArt(seed) {
    const q = ["hiroshige", "hokusai", "seascape", "winter landscape", "harbor", "mountain landscape", "river landscape", "panorama"][seed % 8];
    const r = await fetch("https://api.artic.edu/api/v1/artworks/search?" + new URLSearchParams({ q, limit: "60", fields: "id,title,artist_title,date_display,image_id,thumbnail,is_public_domain" }));
    const wide = ((await r.json()).data || []).filter((a) => a.is_public_domain && a.image_id && a.thumbnail?.width && a.thumbnail.width / a.thumbnail.height >= 1.35);
    const a = wide[seed % wide.length], ratio = 436 / 110, aspect = a.thumbnail.width / a.thumbnail.height;
    let region;
    if (aspect > ratio) { const w = (ratio / aspect) * 100; region = `pct:${((100 - w) / 2).toFixed(2)},0,${w.toFixed(2)},100`; }
    else { const h = (aspect / ratio) * 100; region = `pct:0,${((100 - h) / 2).toFixed(2)},100,${h.toFixed(2)}`; }
    return { kind: "ART OF THE DAY", title: a.title, text: [a.artist_title, a.date_display].filter(Boolean).join(", "), art: `https://www.artic.edu/iiif/2/${a.image_id}/${region}/843,/0/default.jpg`, sample: true };
  }
  const SAMPLE_DAILY = {
    word: SAMPLE.daily,
    prediction: { kind: "TODAY'S PREDICTION", title: "Fortune favours", text: "Ethics gets finished before lunch. Someone at work asks to swap a shift. You say yes to the second coffee." },
  };
  // the clock's letters, drawn once in the paper's own font, so the board can set the time itself
  function clockGlyphs(o) {
    orient(o);
    const out = LAND ? { box: [8, 20, 356, 132], x: M - 4, base: 140, gap: 8, big: {}, small: {} } : { box: [8, 24, 356, 110], x: M - 4, base: 120, gap: 10, big: {}, small: {} };
    for (const ch of "0123456789:") out.big[ch] = glyph(ch, `bold ${LAND ? 120 : 96}px ${SERIF}`);
    for (const ch of ["AM", "PM"]) out.small[ch] = glyph(ch, `bold ${LAND ? 30 : 26}px ${SERIF}`);
    // the status line at the top of every page: time, battery
    out.status = {}; for (const ch of "0123456789:% APMUSB+") out.status[ch] = glyph(ch, `bold 14px ${SANS}`);
    return out;
  }
  // the Spotify corner, for the board to fill in itself: its frame (label, art border, arrows, empty heart,
  // footer), where things go, the filled heart, and the two fonts as letters
  function playingKit(o) {
    const c = document.createElement("canvas");
    draw(c, { board_render: true, orientation: o, playing: { song: "", artist: "", liked: false } }, 3, null);
    const ctx = c.getContext("2d"), [ax, ay, S] = MUSIC.art;
    ctx.fillStyle = "#fff"; ctx.fillRect(ax, ay, S, S); // an empty art box: the board fills it
    const frame = bits(ctx, 0, 0, W, H);
    const hearts = [false, true].map((f) => {
      const h = document.createElement("canvas"); h.width = 48; h.height = 30;
      const hx = h.getContext("2d"); hx.fillStyle = "#fff"; hx.fillRect(0, 0, 48, 30); hx.fillStyle = "#000"; hx.strokeStyle = "#000";
      heart(hx, 24, 14, f);
      return bits(hx, 0, 0, 48, 30);
    });
    const song = {}, artist = {};
    for (let i = 32; i < 127; i++) { const ch = String.fromCharCode(i); song[ch] = glyph(ch, `bold 30px ${SERIF}`); artist[ch] = glyph(ch, `20px ${SANS}`); }
    // heart: drawn 24px left of centre and 14px above the point MUSIC.heartGap below the artist line
    const small = {}; for (const ch of "0123456789:") small[ch] = glyph(ch, `bold 14px ${SANS}`);
    return { w: W, h: H, cx: MUSIC.cx, art: [ax, ay, S], frame, bar: { ...MUSIC.bar, glyphs: small }, heart: { dx: -24, dy: MUSIC.heartGap - 14, empty: hearts[0], full: hearts[1] },
      song: { base: MUSIC.song, lh: MUSIC.lh, max: MUSIC.max, glyphs: song }, artistGap: MUSIC.artistGap, artist: { max: MUSIC.max, glyphs: artist } };
  }
  // a rectangle of a canvas as 1-bit rows (set bit = black)
  function bits(ctx, x0, y0, w, h) {
    const d = ctx.getImageData(x0, y0, w, h).data, rb = Math.ceil(w / 8), out = new Uint8Array(rb * h);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (d[(y * w + x) * 4] < 190) out[y * rb + (x >> 3)] |= 0x80 >> (x & 7);
    let b = ""; for (let i = 0; i < out.length; i += 8192) b += String.fromCharCode(...out.subarray(i, i + 8192));
    return { w, h, bits: btoa(b) };
  }
  // one letter in the paper's font, cropped to its ink, with where it sits from the pen
  function glyph(ch, font) {
    const c = document.createElement("canvas"), ctx = c.getContext("2d");
      c.width = 160; c.height = 140; ctx.fillStyle = "#fff"; ctx.fillRect(0, 0, 160, 140); ctx.fillStyle = "#000"; ctx.font = font; ctx.textBaseline = "alphabetic";
      const adv = ctx.measureText(ch).width; ctx.fillText(ch, 20, 120);
      const d = ctx.getImageData(0, 0, 160, 140).data; let x0 = 160, y0 = 140, x1 = -1, y1 = -1;
      for (let y = 0; y < 140; y++) for (let x = 0; x < 160; x++) if (d[(y * 160 + x) * 4] < 190) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y); }
      if (x1 < 0) return { adv, w: 0, h: 0, ox: 0, oy: 0, bits: "" };
      const w = x1 - x0 + 1, h = y1 - y0 + 1, rb = Math.ceil(w / 8), bytes = new Uint8Array(rb * h);
      for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (d[((y + y0) * 160 + x + x0) * 4] < 190) bytes[y * rb + (x >> 3)] |= 0x80 >> (x & 7);
      return { adv, w, h, ox: x0 - 20, oy: y0 - 120, bits: btoa(String.fromCharCode(...bytes)) };
  }
  window.Eink = { W, H, PAGES, draw, refresh, previewArt, SAMPLE_DAILY, detailCount, clockGlyphs, playingKit, reachKit, appsKit: (o) => { orient(o); return appLayout(); }, HOME, BUILT, GRID, homeLayout: (o) => { orient(o); return homeLayout(); }, fontsReady: () => fontsReady };
})();
