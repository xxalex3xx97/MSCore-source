(function () {
  var d = document, reduce = matchMedia('(prefers-reduced-motion: reduce)').matches;
  function ready(f) { d.readyState === 'loading' ? d.addEventListener('DOMContentLoaded', f) : f(); }
  ready(function () {
    // mark current page in side nav (theme emits no active class); tolerate .html / trailing slash
    var norm = function (p) { return p.replace(/\/$/, '').replace(/\.html$/, ''); }, here = norm(location.pathname);
    d.querySelectorAll('.nav-list-link').forEach(function (a) {
      if (norm(a.pathname) !== here) return;
      a.classList.add('active');
      for (var li = a.closest('li.nav-list-item'); li; li = li.parentElement && li.parentElement.closest('li.nav-list-item')) li.classList.add('active');
    });

    var main = d.querySelector('.main-content');
    if (!main) return;

    // wrap bare tables so they scroll horizontally on mobile
    main.querySelectorAll('table').forEach(function (t) {
      if (t.parentElement.classList.contains('table-wrapper')) return;
      var w = d.createElement('div'); w.className = 'table-wrapper';
      t.parentNode.insertBefore(w, t); w.appendChild(t);
    });

    // code blocks: language label + copy button
    main.querySelectorAll('div.highlighter-rouge').forEach(function (b) {
      var m = /language-([\w+-]+)/.exec(b.className);
      if (m) b.setAttribute('data-lang', m[1]);
      var pre = b.querySelector('pre'); if (!pre) return;
      var btn = d.createElement('button');
      btn.type = 'button'; btn.className = 'ms-copy'; btn.textContent = 'Copy';
      btn.setAttribute('aria-label', 'Copy code to clipboard');
      btn.addEventListener('click', function () {
        var txt = (b.querySelector('code') || pre).innerText;
        var done = function (ok) {
          btn.textContent = ok ? 'Copied' : 'Press Ctrl+C';
          btn.classList.toggle('ok', ok);
          setTimeout(function () { btn.textContent = 'Copy'; btn.classList.remove('ok'); }, 1600);
        };
        if (navigator.clipboard) navigator.clipboard.writeText(txt).then(function () { done(true); }, function () { done(false); });
        else done(false);
      });
      b.appendChild(btn);
    });

    // reveal on scroll (CSS shows everything if .js is absent or motion is reduced)
    var items = main.querySelectorAll('h2, h3, .table-wrapper, div.highlighter-rouge, blockquote');
    if (!reduce && 'IntersectionObserver' in window) {
      var io = new IntersectionObserver(function (es) {
        es.forEach(function (e) {
          if (e.isIntersecting || e.boundingClientRect.top < 0) { e.target.classList.add('in'); io.unobserve(e.target); }
        });
      }, { rootMargin: '0px 0px -8% 0px' });
      items.forEach(function (el) { el.classList.add('ms-reveal'); io.observe(el); });
    }

    // reading progress
    var bar = d.querySelector('.ms-progress');
    if (bar) {
      var tick = false;
      var upd = function () {
        var h = d.documentElement, max = h.scrollHeight - h.clientHeight;
        bar.style.transform = 'scaleX(' + (max > 0 ? Math.min(1, h.scrollTop / max) : 0) + ')';
        tick = false;
      };
      addEventListener('scroll', function () { if (!tick) { tick = true; requestAnimationFrame(upd); } }, { passive: true });
      upd();
    }
  });
})();
