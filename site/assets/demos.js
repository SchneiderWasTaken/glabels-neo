/* gLabels Neo scripted product demos - pure time-driven timeline engine, vanilla JS. */
(function () {
  'use strict';

  var W = 640;
  var reduce = !!(window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches);

  function clamp(v, lo, hi) { return v < lo ? lo : v > hi ? hi : v; }
  function easeOut(p) { return 1 - Math.pow(1 - p, 3); }
  function easeInOut(p) { return p < 0.5 ? 4 * p * p * p : 1 - Math.pow(-2 * p + 2, 3) / 2; }
  function easeCursor(p) {
    var c1 = 1.25, x = p - 1;
    return p < 0.15 ? easeInOut(p) : clamp(1 + (c1 + 1) * x * x * x + c1 * x * x, 0, 1.03);
  }
  function tog(el, cls, on) { if (el) el.classList.toggle(cls, !!on); }
  function mv(el, x, y) { if (el) el.style.transform = 'translate3d(' + x.toFixed(1) + 'px,' + y.toFixed(1) + 'px,0)'; }

  /* Logical (640x400) center of an element inside .demo-win, independent of transforms/scale */
  function centerOf(win, el, ox, oy) {
    if (typeof el === 'string') el = win.querySelector(el);
    if (!el) return { x: 320, y: 200 };
    var x = 0, y = 0, n = el;
    while (n && n !== win) {
      x += n.offsetLeft - (n.scrollLeft || 0);
      y += n.offsetTop - (n.scrollTop || 0);
      n = n.offsetParent;
    }
    return { x: x + el.offsetWidth * 0.5 + (ox || 0), y: y + el.offsetHeight * 0.5 + (oy || 0) };
  }

  /* Timeline builder DSL */
  function timeline() {
    var segs = [], t = 0, steps = [];
    var api = {
      step: function (i) { steps.push({ idx: i, at: t }); return api; },
      moveTo: function (sel, ms, ox, oy) { segs.push({ type: 'move', s: t, e: t + ms, to: sel, ox: ox || 0, oy: oy || 0 }); t += ms; return api; },
      click: function (sel, ms, ox, oy) { var d = ms || 320; segs.push({ type: 'click', s: t, e: t + d, to: sel, ox: ox || 0, oy: oy || 0 }); t += d; return api; },
      drag: function (from, to, ms, opts) { segs.push({ type: 'drag', s: t, e: t + ms, from: from, to: to, opts: opts || {} }); t += ms; return api; },
      type: function (sel, text, ms) { segs.push({ type: 'type', s: t, e: t + ms, sel: sel, text: text }); t += ms; return api; },
      wait: function (ms) { t += ms; return api; },
      build: function (endMs, fadeMs) {
        var f = fadeMs || 620;
        return { segs: segs, steps: steps, duration: t + f, endFrameMs: endMs != null ? endMs : t - 100, fadeStart: t };
      }
    };
    return api;
  }

  function typedText(tl, sel, t) {
    var out = '';
    for (var i = 0; i < tl.segs.length; i++) {
      var s = tl.segs[i];
      if (s.type !== 'type' || s.sel !== sel) continue;
      if (t < s.s) return out;
      if (t >= s.e) { out = s.text; continue; }
      return s.text.slice(0, Math.floor(clamp((t - s.s) / (s.e - s.s || 1), 0, 1) * s.text.length + 0.001));
    }
    return out;
  }

  var CURSOR_SVG = '<svg viewBox="0 0 22 26" width="22" height="26" aria-hidden="true">' +
    '<path d="M2.5 2L2.5 21L7.6 16.1L11.3 23.6L14.5 22L10.8 14.5L18.2 14.5Z" fill="#0f172a" stroke="#fff" stroke-width="1.8" stroke-linejoin="round"/></svg>';

  function attachOverlay(win) {
    var mk = function (c, h) { var d = document.createElement('div'); d.className = c; if (h) d.innerHTML = h; win.appendChild(d); return d; };
    return { trails: [mk('dm-trail'), mk('dm-trail'), mk('dm-trail')], ripple: mk('dm-ripple'), ghost: mk('dm-ghost'), cursor: mk('dm-cursor', CURSOR_SVG), fade: mk('demo-fade') };
  }

  function evalPointer(win, tl, t, ov, hide) {
    if (hide) {
      ov.cursor.style.opacity = ov.ripple.style.opacity = ov.ghost.style.opacity = '0';
      for (var h = 0; h < ov.trails.length; h++) ov.trails[h].style.opacity = '0';
      return { dragging: null, dragP: 0 };
    }
    var cx = 560, cy = 340, vis = false, press = 0, click = null, drag = null, dragP = 0;

    function posAt(seg, p) {
      var a = centerOf(win, seg.from, seg.opts.fox, seg.opts.foy);
      var b = centerOf(win, seg.to, seg.opts.tox, seg.opts.toy);
      var ep = easeInOut(clamp(p, 0, 1));
      var arc = Math.sin(ep * Math.PI) * (seg.opts.arc != null ? seg.opts.arc : -16);
      return { x: a.x + (b.x - a.x) * ep, y: a.y + (b.y - a.y) * ep + arc };
    }

    for (var i = 0; i < tl.segs.length; i++) {
      var s = tl.segs[i];
      if (s.type === 'move') {
        if (t < s.s) break;
        vis = true;
        var tgt = centerOf(win, s.to, s.ox, s.oy);
        if (t <= s.e) { var mp = easeCursor(clamp((t - s.s) / (s.e - s.s || 1), 0, 1)); cx += (tgt.x - cx) * mp; cy += (tgt.y - cy) * mp; break; }
        cx = tgt.x; cy = tgt.y;
      } else if (s.type === 'click') {
        if (t < s.s) break;
        vis = true;
        var cp = centerOf(win, s.to, s.ox, s.oy); cx = cp.x; cy = cp.y;
        var dt = t - s.s;
        if (dt < 130) press = 1;
        if (dt >= 40 && dt < 460) click = { x: cp.x, y: cp.y, p: (dt - 40) / 420 };
      } else if (s.type === 'drag') {
        if (t < s.s) break;
        vis = true;
        if (t <= s.e) {
          dragP = clamp((t - s.s) / (s.e - s.s || 1), 0, 1);
          var pt = posAt(s, dragP); cx = pt.x; cy = pt.y; press = dragP < 0.94 ? 1 : 0; drag = s; break;
        }
        var endP = centerOf(win, s.to, s.opts.tox, s.opts.toy); cx = endP.x; cy = endP.y;
        if (t - s.e < 420) click = { x: endP.x, y: endP.y, p: (t - s.e) / 420 };
      }
    }

    var alpha = vis ? 1 : 0;
    if (t > tl.fadeStart) alpha *= clamp(1 - (t - tl.fadeStart) / 280, 0, 1);
    ov.cursor.style.opacity = alpha.toFixed(3);
    ov.cursor.style.transform = 'translate3d(' + (cx - 2).toFixed(1) + 'px,' + (cy - 2).toFixed(1) + 'px,0) scale(' + (press ? '0.84' : '1') + ')';

    if (click) {
      var rp = clamp(click.p, 0, 1);
      ov.ripple.style.opacity = ((1 - rp) * 0.9).toFixed(3);
      ov.ripple.style.transform = 'translate3d(' + click.x.toFixed(1) + 'px,' + click.y.toFixed(1) + 'px,0) scale(' + (0.35 + rp * 1.15).toFixed(2) + ')';
    } else {
      ov.ripple.style.opacity = '0';
    }

    if (drag && dragP > 0.04 && dragP < 0.97) {
      var dur = drag.e - drag.s;
      for (var k = 0; k < ov.trails.length; k++) {
        var tp = dragP - (k + 1) * (42 / dur);
        if (tp > 0.02) {
          var tpt = posAt(drag, tp);
          ov.trails[k].style.opacity = (0.48 - k * 0.13).toFixed(2);
          ov.trails[k].style.transform = 'translate3d(' + tpt.x.toFixed(1) + 'px,' + tpt.y.toFixed(1) + 'px,0) scale(' + (1 - k * 0.2).toFixed(2) + ')';
        } else ov.trails[k].style.opacity = '0';
      }
      if (drag.opts.chip) {
        ov.ghost.textContent = drag.opts.chip;
        ov.ghost.style.opacity = '0.96';
        ov.ghost.style.transform = 'translate3d(' + (cx + 12).toFixed(1) + 'px,' + (cy - 16).toFixed(1) + 'px,0) rotate(-2.5deg)';
      } else ov.ghost.style.opacity = '0';
    } else {
      for (var j = 0; j < ov.trails.length; j++) ov.trails[j].style.opacity = '0';
      ov.ghost.style.opacity = '0';
    }
    return { dragging: drag, dragP: dragP };
  }

  var ROWS = [
    { name: 'Maya Okafor', street: '2210 Alder Street, Apt 4B', city: 'Seattle, WA 98122', order: '20418' },
    { name: 'Tomas Berg', street: '48 Quay Road', city: 'Portland, ME 04101', order: '20419' },
    { name: 'Priya Raman', street: '907 Mission Street', city: 'San Francisco, CA', order: '20420' },
    { name: 'Luca Ferri', street: '15 Canal Walk', city: 'Austin, TX 78701', order: '20421' }
  ];

  /* ---- Scenes (pure render(e, win, t, ptr)) ---- */
  var SCENES = {};

  SCENES.hero = function () {
    var tl = timeline()
      .step(0).moveTo('[data-el="name-box"]', 450, 26, 4).click('[data-el="name-box"]', 300, 26, 4)
      .step(1).drag('[data-el="name-box"]', '[data-el="name-box"]', 1100, { fox: 26, foy: 4, tox: 0, toy: 0, arc: -4 }).wait(950)
      .step(2).moveTo('[data-el="next-row"]', 650).click('[data-el="next-row"]', 340).wait(850).click('[data-el="next-row"]', 340).wait(950)
      .step(3).click('[data-el="next-row"]', 340).wait(1150).build(6700, 620);
    return {
      tl: tl, keyTimes: { start: 520, mid: 1380, end: 5100 },
      render: function (e, win, t) {
        var dx = 26, dy = 5;
        if (t >= 750 && t <= 1850) { var p = easeInOut((t - 750) / 1100); dx = 26 * (1 - p); dy = 5 * (1 - p); }
        else if (t > 1850) dx = dy = 0;
        mv(e['name-box'], dx, dy);
        var sel = t >= 520 && t < 3100;
        tog(e['name-box'], 'on', sel); tog(e['ctx-text'], 'show', sel); tog(e.guide, 'on', t >= 1620 && t < 2900);
        var r = t < 3550 ? 0 : t < 4740 ? 1 : t < 6030 ? 2 : 0, row = ROWS[r];
        e['name-val'].textContent = row.name; e['street-val'].textContent = row.street;
        e['city-val'].textContent = row.city; e['order-val'].textContent = 'Order ' + row.order;
        e['row-label'].textContent = 'Row ' + (r + 1) + ' of 6';
        tog(e['next-row'], 'hi', (t >= 3400 && t < 3850) || (t >= 4590 && t < 5040) || (t >= 5880 && t < 6330));
        tog(e.bars, 'alt-b', r % 2 === 1);
      }
    };
  };

  SCENES.pick = function () {
    var tl = timeline()
      .step(0).moveTo('[data-el="search"]', 600).click('[data-el="search"]', 320)
      .step(1).type('[data-el="search"]', '5160', 1100).wait(300)
      .step(2).moveTo('[data-el="card-5160"]', 620).click('[data-el="card-5160"]', 360)
      .step(3).wait(1750).moveTo('[data-el="select-btn"]', 550).click('[data-el="select-btn"]', 320).wait(1250).build(6400, 620);
    return {
      tl: tl, keyTimes: { start: 400, mid: 2050, end: 5600 },
      render: function (e, win, t) {
        var txt = typedText(tl, '[data-el="search"]', t), n = txt.length, picked = t >= 3020;
        tog(e.search, 'focus', t >= 660 && t < 2450);
        e['search-txt'].textContent = txt || (t < 660 ? 'Search templates...' : '');
        e['search-txt'].style.opacity = txt ? '1' : '0.45';
        tog(e['search-caret'], 'on', t >= 680 && t < 2320 && Math.floor(t / 280) % 2 === 0);
        e['match-count'].textContent = n === 0 ? '1,495 built-in templates' : n < 3 ? '24 matching sheets' : '3 matching sheets';
        var cards = win.querySelectorAll('[data-card]');
        for (var i = 0; i < cards.length; i++) {
          var c = cards[i].getAttribute('data-card');
          var m = n === 0 || (n < 3 ? c.indexOf('5') === 0 : (c === '5160' || c === '8160' || c === '5260'));
          tog(cards[i], 'dim', !m); tog(cards[i], 'hit', n >= 3 && m && !picked); tog(cards[i], 'sel', picked && c === '5160');
        }
        e['pick-title'].textContent = picked ? 'Avery 5160' : 'Select a product';
        e['pick-spec'].textContent = picked ? 'US Letter · 30 per sheet · 2-5/8 x 1 in' : 'Pick a sheet to inspect its layout';
        tog(e['select-btn'], 'accent', picked);
        var slots = win.querySelectorAll('.pick-slot');
        for (var s = 0; s < slots.length; s++) tog(slots[s], 'on', picked && t >= 3120 + s * 45);
      }
    };
  };

  SCENES.design = function () {
    var tl = timeline()
      .step(0).moveTo('[data-el="tool-text"]', 620).click('[data-el="tool-text"]', 320).moveTo('[data-el="obj-shipto"]', 560).click('[data-el="obj-shipto"]', 260)
      .step(1).type('[data-el="obj-shipto"]', 'SHIP TO', 1100).wait(280)
      .step(2).moveTo('[data-el="obj-name"]', 560, 44, 8).drag('[data-el="obj-name"]', '[data-el="obj-name"]', 1250, { fox: 44, foy: 8, tox: 0, toy: 0, arc: -5 }).wait(700)
      .step(3).moveTo('[data-el="tool-barcode"]', 620).click('[data-el="tool-barcode"]', 320).moveTo('[data-el="obj-bc"]', 580).click('[data-el="obj-bc"]', 340).wait(1150).build(8000, 620);
    return {
      tl: tl, keyTimes: { start: 680, mid: 4350, end: 7800 },
      render: function (e, win, t) {
        tog(e['tool-text'], 'on', t >= 680 && t < 3180);
        tog(e['tool-barcode'], 'on', t >= 6320 && t < 7700);
        var vis = t >= 1560;
        e['obj-shipto'].style.opacity = vis ? '1' : '0';
        tog(e['obj-shipto'], 'on', vis && t < 3200);
        e['shipto-txt'].textContent = typedText(tl, '[data-el="obj-shipto"]', t);
        tog(e['shipto-caret'], 'on', t >= 1620 && t < 2960 && Math.floor(t / 240) % 2 === 0);
        var dx = 44, dy = 8;
        if (t >= 3700 && t <= 4950) { var p = easeInOut((t - 3700) / 1250); dx = 44 * (1 - p); dy = 8 * (1 - p); }
        else if (t > 4950) dx = dy = 0;
        mv(e['obj-name'], dx, dy);
        tog(e['obj-name'], 'on', t >= 3520 && t < 5720);
        tog(e.guide, 'on', t >= 4780 && t < 5760);
        tog(e['ctx-text'], 'show', (vis && t < 3200) || (t >= 3520 && t < 5720));
        var bp = t >= 7220 ? clamp((t - 7220) / 360, 0, 1) : 0;
        e['obj-bc'].style.opacity = bp.toFixed(2);
        tog(e['obj-bc'], 'on', t >= 7220 && t < 8250);
        e['bc-bars'].style.transform = 'scaleY(' + (0.2 + 0.8 * easeOut(bp)).toFixed(3) + ')';
        e['bc-bars'].style.transformOrigin = 'bottom';
      }
    };
  };

  SCENES.data = function () {
    var tl = timeline()
      .step(0).moveTo('[data-el="btn-connect"]', 580).click('[data-el="btn-connect"]', 300).moveTo('[data-el="opt-csv"]', 420).click('[data-el="opt-csv"]', 300).wait(450)
      .step(1).moveTo('[data-el="chip-name"]', 480).drag('[data-el="chip-name"]', '[data-el="slot-name"]', 1120, { chip: '⋮⋮ name', arc: -20 }).wait(220)
      .moveTo('[data-el="chip-city"]', 420).drag('[data-el="chip-city"]', '[data-el="slot-city"]', 1120, { chip: '⋮⋮ city', arc: -16 }).wait(220)
      .step(2).moveTo('[data-el="chip-order"]', 420).drag('[data-el="chip-order"]', '[data-el="slot-order"]', 1120, { chip: '⋮⋮ order', arc: -14 }).wait(300)
      .step(3).wait(3100).build(9800, 650);
    return {
      tl: tl, keyTimes: { start: 960, mid: 3150, end: 9400 },
      render: function (e, win, t, ptr) {
        var open = t >= 640 && t < 1420, conn = t >= 1420;
        tog(e['btn-connect'], 'on', open); tog(e['connect-menu'], 'open', open); tog(e['opt-csv'], 'hi', t >= 1080 && t < 1420);
        tog(e['tab-obj'], 'on', !conn); tog(e['tab-data'], 'on', conn);
        var sp = conn ? easeOut(clamp((t - 1420) / 420, 0, 1)) : 0;
        e['data-panel'].style.opacity = sp.toFixed(2); mv(e['data-panel'], (1 - sp) * 28, 0);
        var hasN = t >= 3650, hasC = t >= 5410, hasO = t >= 7170, live = t >= 7470;
        var r = !live ? 0 : t < 8250 ? 0 : t < 9050 ? 1 : t < 9850 ? 2 : 3, row = ROWS[r];
        var dSel = ptr.dragging ? ptr.dragging.to : '';
        var chips = [['name', hasN], ['city', hasC], ['order', hasO]];
        for (var i = 0; i < chips.length; i++) {
          var k = chips[i][0], bound = chips[i][1], sel = '[data-el="slot-' + k + '"]';
          tog(e['slot-' + k], 'drop', dSel === sel && ptr.dragP > 0.45);
          tog(e['slot-' + k], 'bound', bound);
          tog(e['chip-' + k], 'grab', dSel === sel);
          var tag = e['chip-' + k].querySelector('.d-chip-r');
          tag.textContent = bound ? 'On label' : 'Drag me'; tog(tag, 'on', bound);
        }
        e['slot-name'].innerHTML = !hasN ? 'Drop column for recipient name' : !live ? '<span class="m-token">${name}</span>' : '<span class="hero-name" style="font-size:20px">' + row.name + '</span>';
        e['slot-city'].innerHTML = !hasC ? 'Drop column for city' : !live ? '<span class="m-token">${city}</span>' : '<span style="font-size:12px;color:#334155;font-weight:500">' + row.street + '<br>' + row.city + '</span>';
        e['slot-order'].innerHTML = !hasO ? 'Drop column for barcode' : !live
          ? '<div style="display:flex;align-items:center;justify-content:space-between"><div class="m-bars" style="height:24px;width:136px;opacity:.55"></div><span class="m-token">${order}</span></div>'
          : '<div style="display:flex;align-items:center;justify-content:space-between"><div class="m-bars ' + (r % 2 ? 'alt-b' : '') + '" style="height:26px;width:142px"></div><b style="font-size:11.5px;color:#0f172a">Order ' + row.order + '</b></div>';
        e['row-bar'].style.opacity = live ? '1' : '0.45';
        e['row-label'].textContent = live ? ('Row ' + (r + 1) + ' of 6 · ' + row.name.split(' ')[0]) : 'Live preview ready';
      }
    };
  };

  SCENES.print = function () {
    var tl = timeline().step(0).wait(2300).step(1).moveTo('[data-el="btn-print"]', 650).click('[data-el="btn-print"]', 340).step(2).wait(2250).step(3).wait(2350).build(7200, 620);
    return {
      tl: tl, keyTimes: { start: 1150, mid: 4300, end: 6900 },
      render: function (e, win, t) {
        var chks = win.querySelectorAll('.pr-chk'), done = 0;
        for (var i = 0; i < chks.length; i++) { var ok = t >= 380 + i * 440; tog(chks[i], 'ok', ok); if (ok) done++; }
        e['chk-badge'].textContent = done < 4 ? ('Checking ' + done + '/4...') : 'Ready · 30 labels';
        e['btn-print'].style.transform = (t >= 2950 && t < 3120) ? 'scale(0.94)' : 'none';
        var slots = win.querySelectorAll('.pr-slot'), filled = 0;
        for (var s = 0; s < slots.length; s++) { var on = t >= 3250 + s * 62; tog(slots[s], 'fill', on); if (on) filled++; }
        e['sheet-cap'].textContent = filled === 0 ? 'Avery 5160 · 30 slots ready' : filled < 30 ? ('Printing ' + filled + ' of 30...') : 'Printed 30 of 30 · Page 1 of 1';
        var hp = t >= 5540 ? easeOut(clamp((t - 5540) / 380, 0, 1)) : 0;
        e['history-new'].style.opacity = hp.toFixed(2); mv(e['history-new'], 0, (1 - hp) * -10);
      }
    };
  };

  SCENES.designer = function () {
    var tl = timeline()
      .step(0).moveTo('[data-el="inp-w"]', 520).click('[data-el="inp-w"]', 260).type('[data-el="inp-w"]', '3.50', 950)
      .step(1).moveTo('[data-el="inp-h"]', 480).click('[data-el="inp-h"]', 260).type('[data-el="inp-h"]', '1.75', 950)
      .step(2).moveTo('[data-el="inp-r"]', 480).click('[data-el="inp-r"]', 260).type('[data-el="inp-r"]', '0.18', 850)
      .step(3).moveTo('[data-el="btn-next"]', 580).click('[data-el="btn-next"]', 340).wait(1850).build(7200, 620);
    return {
      tl: tl, keyTimes: { start: 500, mid: 3200, end: 6900 },
      render: function (e, win, t) {
        var tw = typedText(tl, '[data-el="inp-w"]', t), th = typedText(tl, '[data-el="inp-h"]', t), tr = typedText(tl, '[data-el="inp-r"]', t);
        tog(e['inp-w'], 'focus', t >= 580 && t < 1850); tog(e['inp-h'], 'focus', t >= 2250 && t < 3520); tog(e['inp-r'], 'focus', t >= 3950 && t < 5120);
        e['val-w'].textContent = tw || (t < 780 ? '2.00' : '');
        e['val-h'].textContent = th || (t < 2470 ? '1.00' : '');
        e['val-r'].textContent = tr || (t < 4160 ? '0.00' : '');
        var pw = easeOut(clamp((t - 780) / 950, 0, 1)), ph = easeOut(clamp((t - 2470) / 950, 0, 1)), pr = easeOut(clamp((t - 4160) / 850, 0, 1));
        e['live-label'].style.width = (102 + 64 * pw).toFixed(1) + 'px';
        e['live-label'].style.height = (60 + 42 * ph).toFixed(1) + 'px';
        e['live-label'].style.borderRadius = (14 * pr).toFixed(1) + 'px';
        e['dim-w'].textContent = (2.0 + 1.5 * pw).toFixed(2) + ' in';
        e['dim-h'].textContent = (1.0 + 0.75 * ph).toFixed(2) + ' in';
        var saved = t >= 5780, idx = t < 5620 ? 3 : t < 6100 ? 4 : 5;
        tog(e['td-saved'], 'on', saved);
        var st = win.querySelectorAll('.td-step');
        for (var i = 0; i < st.length; i++) { tog(st[i], 'done', i < idx || (saved && i <= 5)); tog(st[i], 'on', i === idx && !saved); }
      }
    };
  };

  SCENES.cli = function () {
    var cmd = 'glabelsneo print shipping.glabels --data orders.csv --printer default --dry-run --format json';
    var tl = timeline().step(0).type('[data-el="cli-cmd"]', cmd, 3000).step(1).wait(320).step(2).wait(2500).step(3).wait(2100).build(7200, 620);
    tl.steps[1].at = 2150;
    return {
      tl: tl, hideCursor: true, keyTimes: { start: 1100, mid: 4550, end: 7100 },
      render: function (e, win, t) {
        e['cli-cmd'].textContent = typedText(tl, '[data-el="cli-cmd"]', t);
        tog(e['cli-caret'], 'on', t < 3320 && Math.floor(t / 240) % 2 === 0);
        var lines = win.querySelectorAll('.cli-out li');
        for (var i = 0; i < lines.length; i++) tog(lines[i], 'on', t >= 3320 + i * 210);
        tog(e['cli-status'], 'on', t >= 5850);
      }
    };
  };

  /* ---- Controller & public window.__demos API ---- */
  var instances = {};

  function mount(rootEl) {
    var id = rootEl.getAttribute('data-demo'), factory = SCENES[id];
    var stage = rootEl.querySelector('.demo-stage'), win = rootEl.querySelector('.demo-win');
    if (!factory || !stage || !win) return;

    var elMap = {};
    win.querySelectorAll('[data-el]').forEach(function (n) { elMap[n.getAttribute('data-el')] = n; });

    var scene = factory(), tl = scene.tl, ov = attachOverlay(win);
    var chips = rootEl.querySelectorAll('.step-chip');
    var toggleBtn = rootEl.querySelector('[data-action="toggle"]');
    var replayBtn = rootEl.querySelector('[data-action="replay"]');
    var progBar = rootEl.querySelector('.demo-prog i');

    function fit() { var w = stage.clientWidth; if (w > 0) win.style.setProperty('--scale', (w / W).toFixed(4)); }
    fit();
    if ('ResizeObserver' in window) new ResizeObserver(fit).observe(stage);
    else window.addEventListener('resize', fit);

    var st = { t: reduce ? tl.endFrameMs : 0, playing: false, paused: reduce, vis: false, raf: 0, last: 0, locked: false };

    function stepAt(ms) {
      var idx = 0;
      for (var i = 0; i < tl.steps.length; i++) if (ms >= tl.steps[i].at) idx = tl.steps[i].idx;
      return idx;
    }

    function draw(ms) {
      var c = ((ms % tl.duration) + tl.duration) % tl.duration;
      st.t = c;
      var ptr = evalPointer(win, tl, c, ov, !!scene.hideCursor);
      scene.render(elMap, win, c, ptr);
      var f = 0;
      if (c >= tl.fadeStart) { var fp = (c - tl.fadeStart) / (tl.duration - tl.fadeStart || 1); f = fp < 0.55 ? fp / 0.55 : (1 - fp) / 0.45; }
      ov.fade.style.opacity = clamp(f, 0, 1).toFixed(3);
      var si = stepAt(c);
      for (var i = 0; i < chips.length; i++) { tog(chips[i], 'is-active', i === si); tog(chips[i], 'is-done', i < si); }
      if (progBar) progBar.style.transform = 'scaleX(' + clamp(c / tl.fadeStart, 0, 1).toFixed(3) + ')';
      return si;
    }

    function syncBtn() {
      if (!toggleBtn) return;
      toggleBtn.textContent = st.playing ? 'Pause' : 'Play';
      toggleBtn.setAttribute('aria-pressed', st.playing ? 'true' : 'false');
    }

    function tick(ts) {
      if (!st.playing) return;
      if (!st.last) st.last = ts;
      var dt = Math.min(80, ts - st.last); st.last = ts;
      draw(st.t + dt);
      st.raf = requestAnimationFrame(tick);
    }

    function play() { st.locked = false; if (st.playing) return; st.playing = true; st.last = 0; syncBtn(); st.raf = requestAnimationFrame(tick); }
    function pause() { if (!st.playing) { syncBtn(); return; } st.playing = false; cancelAnimationFrame(st.raf); syncBtn(); }

    if (toggleBtn) toggleBtn.addEventListener('click', function () { if (st.playing) { st.paused = true; pause(); } else { st.paused = false; play(); } });
    if (replayBtn) replayBtn.addEventListener('click', function () { st.paused = false; draw(0); play(); });
    for (var c = 0; c < chips.length; c++) {
      (function (idx) {
        chips[idx].addEventListener('click', function () {
          var m = tl.steps[idx]; if (m) { draw(m.at + 40); if (!st.paused) play(); }
        });
      })(c);
    }

    if ('IntersectionObserver' in window) {
      new IntersectionObserver(function (entries) {
        st.vis = entries[0].isIntersecting;
        if (st.vis && !st.paused && !st.locked && !document.hidden) play();
        else if (!st.vis) pause();
      }, { threshold: 0.16 }).observe(stage);
    } else if (!reduce) play();

    document.addEventListener('visibilitychange', function () {
      if (document.hidden) pause();
      else if (st.vis && !st.paused && !st.locked) play();
    });

    draw(reduce ? tl.endFrameMs : (id === 'hero' ? 0 : tl.endFrameMs));
    syncBtn();

    instances[id] = {
      seek: function (ms) { st.locked = true; pause(); fit(); return { id: id, ms: ms, duration: tl.duration, endFrameMs: tl.endFrameMs, step: draw(ms) }; },
      play: function () { st.paused = false; play(); },
      pause: function () { st.paused = true; pause(); },
      info: function () { return { duration: tl.duration, endFrameMs: tl.endFrameMs, keyTimes: scene.keyTimes }; }
    };
  }

  function boot() { document.querySelectorAll('[data-demo]').forEach(mount); }
  window.__demos = {
    ids: Object.keys(SCENES),
    seek: function (id, ms) { return instances[id] ? instances[id].seek(ms) : null; },
    play: function (id) { if (instances[id]) instances[id].play(); },
    pause: function (id) { if (instances[id]) instances[id].pause(); },
    info: function (id) { return instances[id] ? instances[id].info() : null; }
  };
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', boot);
  else boot();
})();
