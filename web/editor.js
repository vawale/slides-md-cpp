// Live editor: markdown on one side, the regular viewer (index.html) in an
// iframe on the other. The iframe keeps the presenter's keyboard shortcuts,
// slide scaling and #/n URLs away from this page. Takes the viewer's URL
// parameters (?deck=, ?renderer=).
const RENDER_DELAY_MS = 150;

const source = document.getElementById('source');
const preview = document.getElementById('preview');
const status = document.getElementById('status');
const buttons = {
  reset: document.getElementById('reset'),
  download: document.getElementById('download'),
  present: document.getElementById('present'),
};

const deckPath = new URLSearchParams(location.search).get('deck') ?? 'demo.md';

// The draft is kept in this browser only. Storage may be full or disabled;
// editing works without it.
const draft = {
  key: `slides-md:draft:${new URL(deckPath, location.href).href}`,
  load() {
    try {
      return localStorage.getItem(this.key);
    } catch {
      return null;
    }
  },
  // Returns whether the draft was saved; null removes it.
  save(markdown) {
    try {
      if (markdown === null) localStorage.removeItem(this.key);
      else localStorage.setItem(this.key, markdown);
      return true;
    } catch {
      return false;
    }
  },
};

async function loadViewer() {
  const loaded = new Promise((resolve) => preview.addEventListener('load', resolve, { once: true }));
  preview.src = `index.html${location.search}`;
  await loaded;
  const { slidesMd } = preview.contentWindow;
  if (!slidesMd?.viewer) throw new Error('the slide viewer did not load');
  return slidesMd.viewer;
}

async function main() {
  const viewer = await loadViewer();
  // Textareas normalize line endings; do the same to compare with the original.
  const original = viewer.markdown.replace(/\r\n?/g, '\n');
  let startLines = [];
  let cursorSlide = -1;
  let timer = 0;

  const slideAtCursor = () => {
    const line = source.value.slice(0, source.selectionStart).split('\n').length - 1;
    return Math.max(0, startLines.findLastIndex((start) => start <= line));
  };

  const render = () => {
    clearTimeout(timer);
    timer = 0;
    startLines = viewer.slideStartLines(source.value);
    cursorSlide = slideAtCursor();
    viewer.setDeck(source.value, cursorSlide);
  };

  const saveDraft = () => {
    const edited = source.value !== original;
    const saved = draft.save(edited ? source.value : null);
    buttons.reset.disabled = !edited;
    if (!edited) status.textContent = '';
    else status.textContent = saved ? 'Draft saved in this browser' : 'Draft not saved';
  };

  const setSource = (markdown) => {
    source.value = markdown;
    source.setSelectionRange(0, 0);
    source.scrollTop = 0;
    render();
    saveDraft();
  };

  source.addEventListener('input', () => {
    saveDraft();
    clearTimeout(timer);
    timer = setTimeout(render, RENDER_DELAY_MS);
  });

  // Show the slide being edited when the cursor moves to another one. While a
  // render is pending the start lines are out of date, and it will do this.
  const followCursor = () => {
    if (timer !== 0 || document.activeElement !== source) return;
    const slide = slideAtCursor();
    if (slide === cursorSlide) return;
    cursorSlide = slide;
    viewer.show(slide);
  };
  document.addEventListener('selectionchange', followCursor);
  // Not every browser reports selection changes inside a textarea.
  for (const type of ['keyup', 'pointerup', 'focus']) source.addEventListener(type, followCursor);

  buttons.reset.addEventListener('click', () => {
    if (confirm('Discard your changes and go back to the original deck?')) setSource(original);
  });
  buttons.download.addEventListener('click', () => {
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([source.value], { type: 'text/markdown' }));
    link.download = deckPath.split(/[?#]/)[0].split('/').pop() || 'deck.md';
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
  });
  buttons.present.addEventListener('click', async () => {
    if (timer !== 0) render();
    await preview.requestFullscreen();
    preview.contentWindow.focus(); // so the arrow keys work right away
  });

  setSource(draft.load() ?? original);
  source.disabled = false;
  buttons.download.disabled = false;
  buttons.present.disabled = false;
  buttons.present.hidden = !document.fullscreenEnabled; // e.g. Safari on iPhone
}

main().catch((error) => {
  status.textContent = error.message ?? String(error);
  status.classList.add('failed');
  console.error(error);
});
