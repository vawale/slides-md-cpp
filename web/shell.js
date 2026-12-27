// WASM viewer: fetches a markdown deck from the same site (?deck=path.md), renders
// it with the C++ core compiled to WebAssembly, then hands over to presenter.js.
// Also the live preview of the editor (editor.js), through `slidesMd.viewer`.

// "?v=..." as set by the build (cmake/VersionWebPage.cmake). Everything loaded from
// here gets it too, so that a browser never mixes cached files of two versions.
const VERSION = new URL(import.meta.url).search;

const slidesMd = globalThis.slidesMd;
const deckEl = document.getElementById('deck');

function toArray(vector) {
  const out = [];
  for (let i = 0; i < vector.size(); ++i) out.push(vector.get(i));
  vector.delete();
  return out;
}

async function main() {
  const params = new URLSearchParams(location.search);
  const deckUrl = new URL(params.get('deck') ?? 'demo.md', location.href);
  // The viewer may be hosted publicly: don't let a link make it present someone
  // else's deck under this site's name. mode: 'same-origin' covers redirects.
  if (deckUrl.origin !== location.origin) {
    throw new Error(`decks must be on the same site as the viewer: ${deckUrl}`);
  }

  const [module, markdown] = await Promise.all([
    import(`./slides_md.js${VERSION}`).then(({ default: createSlidesMd }) =>
      createSlidesMd({ locateFile: (file) => new URL(file + VERSION, import.meta.url).href })),
    // Decks change all the time: always revalidate rather than let the browser
    // reuse a heuristically cached copy (simple servers send no cache headers).
    fetch(deckUrl, { cache: 'no-cache', mode: 'same-origin' }).then((r) => {
      if (!r.ok) throw new Error(`failed to load ${deckUrl}: ${r.status}`);
      return r.text();
    }),
  ]);

  // Raw .ply files are parsed, downsampled and packed by the C++ core.
  slidesMd.pointCloudLoader = (bytes, maxPoints) => {
    const result = module.packPointCloud(bytes, maxPoints ?? module.defaultMaxPoints);
    if (result.error) throw new Error(result.error);
    return result.data.buffer;
  };

  // ?renderer=threejs|webgl2 picks the point cloud renderer for the whole deck.
  slidesMd.defaultRenderer = params.get('renderer') ?? slidesMd.defaultRenderer;
  slidesMd.loadWebgl2Module = () => import(`./slides_md_webgl2.js${VERSION}`).then((m) => m.default());

  // Files added in the editor: name -> blob: URL. They take precedence over
  // files on the server.
  let localFiles = new Map();
  const findLocalFile = (src) => {
    const name = src.replace(/^\.\//, '');
    if (localFiles.has(name)) return localFiles.get(name);
    try {
      return localFiles.get(decodeURIComponent(name));
    } catch {
      return undefined; // a stray "%"
    }
  };

  const createSlide = (html) => {
    // Build in an inert <template> so images don't start loading before their
    // URLs are resolved.
    const template = document.createElement('template');
    template.innerHTML = `<section class="slide">${html}</section>`;
    for (const img of template.content.querySelectorAll('img[src]')) {
      img.setAttribute('src', findLocalFile(img.getAttribute('src')) ?? img.getAttribute('src'));
    }
    for (const el of template.content.querySelectorAll('[data-src]')) {
      el.dataset.src = findLocalFile(el.dataset.src) ?? el.dataset.src;
    }
    slidesMd.resolveUrls(template.content, deckUrl);
    return document.importNode(template.content.firstElementChild, true);
  };

  let rendered = []; // { html, element } per slide
  // Renders `source`, reusing the elements of slides whose HTML is unchanged.
  const render = (source) => {
    const reusable = Map.groupBy(rendered, (slide) => slide.html);
    rendered = toArray(module.renderDeck(source)).map(
      (html) => reusable.get(html)?.shift() ?? { html, element: createSlide(html) });
    return rendered.map((slide) => slide.element);
  };

  deckEl.replaceChildren(...render(markdown));
  const presentation = slidesMd.present();
  return {
    markdown, // the deck as loaded
    setDeck: (source, index) => presentation.update(render(source), index),
    // Sets the local files (see above); takes effect at the next setDeck().
    setLocalFiles: (files) => {
      localFiles = files;
      rendered = [];
    },
    show: presentation.show,
    // The line (from 0) that each slide of `source` starts on.
    slideStartLines: (source) => toArray(module.slideStartLines(source)),
  };
}

// Promise of the viewer, set before the page's load event.
slidesMd.viewer = main();
slidesMd.viewer.catch((err) => {
  deckEl.innerHTML = `<section class="slide present"><pre class="error"></pre></section>`;
  deckEl.querySelector('.error').textContent = String(err);
  console.error(err);
});
