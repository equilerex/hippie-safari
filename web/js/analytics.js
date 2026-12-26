// Page views in the owner's own Plausible. No cookies. Only on the published site,
// so local tests don't count. All GitHub Pages projects share the equilerex.github.io
// dashboard, so views are filed there under /hippie-safari/ whatever the address is.
if (['safari.jookoi.com', 'equilerex.github.io'].includes(location.hostname)) {
  window.plausible = window.plausible || function plausible(...args) { (window.plausible.q ||= []).push(args); };
  window.plausible.init ||= (options) => { window.plausible.o = options || {}; };
  const script = document.createElement('script');
  script.async = true;
  script.src = 'https://thezoo.jookoi.com/js/pa-6vsep_VfoM4BwILC7TqJf.js';
  document.head.append(script);
  window.plausible.init({
    transformRequest(payload) {
      const page = location.pathname.replace(/^\/hippie-safari(?=\/)/, '');
      payload.u = `https://equilerex.github.io/hippie-safari${page}${location.search}`;
      return payload;
    },
  });
}
