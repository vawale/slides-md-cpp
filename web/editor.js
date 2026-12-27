// Live editor: markdown on one side, the regular viewer (index.html) in an
// iframe on the other. The iframe keeps the presenter's keyboard shortcuts,
// slide scaling and #/n URLs away from this page. Takes the viewer's URL
// parameters (?deck=, ?renderer=).
// "?v=..." as set by the build. The preview and the imports must be of the same
// version as this file, whatever the browser has cached.
const VERSION = new URL(import.meta.url).searchParams.get('v') ?? '';
const { LocalFiles } = await import(`./editor_files.js?v=${VERSION}`);

const RENDER_DELAY_MS = 150;
// A PLY file is held in memory twice while it is read, and WebAssembly memory
// ends at 2 GB.
const MAX_PLY_BYTES = 500e6;

const source = document.getElementById('source');
const preview = document.getElementById('preview');
const status = document.getElementById('status');
const picker = document.getElementById('picker');
const fileList = document.getElementById('files');
const buttons = {
  add: document.getElementById('add'),
  reset: document.getElementById('reset'),
  download: document.getElementById('download'),
  present: document.getElementById('present'),
};

const deckPath = new URLSearchParams(location.search).get('deck') ?? 'demo.md';

// The draft is kept in this browser only. Storage may be full or disabled;
// editing works without it.
const deckKey = new URL(deckPath, location.href).href;
const draft = {
  key: `slides-md:draft:${deckKey}`,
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

const isPly = (name) => /\.ply$/i.test(name);

const formatSize = (bytes) =>
  bytes < 1e6 ? `${Math.ceil(bytes / 1e3)} kB` : `${(bytes / 1e6).toFixed(bytes < 1e7 ? 1 : 0)} MB`;

// Markdown that shows the file called `name`.
function snippet(name) {
  if (isPly(name)) return `\`\`\`pointcloud src="${name}"\n\`\`\`\n`;
  const alt = name.replace(/\.[^.]*$/, '').replace(/[\[\]\\]/g, '');
  // Spaces and parentheses are only allowed between angle brackets.
  return `![${alt}](${/[\s()]/.test(name) ? `<${name}>` : name})`;
}

async function loadViewer() {
  const loaded = new Promise((resolve) => preview.addEventListener('load', resolve, { once: true }));
  const params = new URLSearchParams(location.search);
  params.set('v', VERSION);
  preview.src = `index.html?${params}`;
  await loaded;
  const { slidesMd } = preview.contentWindow;
  if (!slidesMd?.viewer) throw new Error('the slide viewer did not load');
  return slidesMd.viewer;
}

async function main() {
  const viewer = await loadViewer();
  // Textareas normalize line endings; do the same to compare with the original.
  const original = viewer.markdown.replace(/\r\n?/g, '\n');
  const files = new LocalFiles(deckKey);
  await files.load();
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

  const updateReset = () => {
    buttons.reset.disabled = source.value === original && files.files.size === 0;
  };

  const saveDraft = () => {
    const edited = source.value !== original;
    const saved = draft.save(edited ? source.value : null);
    updateReset();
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

  // Replaces the selection, through the browser's undo history if possible.
  const insert = (text) => {
    source.focus();
    if (!document.execCommand('insertText', false, text)) {
      source.setRangeText(text, source.selectionStart, source.selectionEnd, 'end');
      source.dispatchEvent(new Event('input'));
    }
  };

  // Call after the local files changed.
  const updateFiles = () => {
    viewer.setLocalFiles(files.urls());
    fileList.replaceChildren(...[...files.files].map(([name, { blob }]) => {
      const item = document.createElement('li');
      const label = document.createElement('span');
      label.className = 'name';
      label.textContent = label.title = name;
      const size = document.createElement('span');
      size.className = 'size';
      size.textContent = formatSize(blob.size);
      const remove = document.createElement('button');
      remove.type = 'button';
      remove.textContent = '×';
      remove.title = `Remove ${name} from this browser`;
      remove.setAttribute('aria-label', remove.title);
      remove.addEventListener('click', async () => {
        if (!confirm(`Remove ${name} from this browser? The file on your computer is not affected.`)) return;
        await files.remove(name);
        updateFiles();
        render();
      });
      item.append(label, size, remove);
      return item;
    }));
    fileList.hidden = files.files.size === 0;
    updateReset();
  };

  // Adds images and point clouds and refers to the new ones at the cursor. A
  // file with the name of an earlier one replaces it.
  const addFiles = async (added) => {
    const problems = [];
    const names = [];
    for (const file of added) {
      // These characters would end the file name in the markdown.
      const name = file.name.replace(/["<>`\\\n]/g, '_');
      if (!isPly(name) && !file.type.startsWith('image/')) {
        problems.push(`${name} is not an image or a .ply file`);
      } else if (isPly(name) && file.size > MAX_PLY_BYTES) {
        problems.push(`${name} is over ${formatSize(MAX_PLY_BYTES)}`);
      } else {
        status.textContent = `Adding ${name}…`;
        if (!(await files.add(name, file))) {
          problems.push(`${name} could not be stored, so it is gone when you close this page`);
        }
        names.push(name);
      }
    }
    if (names.length > 0) {
      updateFiles();
      const missing = names.filter((name) => !source.value.includes(name));
      if (missing.length > 0) {
        const atLineStart = source.selectionStart === 0 || source.value[source.selectionStart - 1] === '\n';
        const separator = isPly(missing[0]) && !atLineStart ? '\n\n' : '';
        insert(separator + missing.map(snippet).join('\n'));
      }
      render();
      saveDraft();
    }
    if (problems.length > 0) status.textContent = problems.join('; ');
  };

  // Files can be dropped anywhere, also on the slides, which are a separate
  // document. Without this the browser would open the file instead.
  const hasFiles = (event) => event.dataTransfer?.types.includes('Files');
  for (const target of [document, preview.contentDocument]) {
    target.addEventListener('dragover', (event) => {
      if (!hasFiles(event)) return;
      event.preventDefault();
      document.body.classList.add('dropping');
    });
    target.addEventListener('dragleave', (event) => {
      if (!event.relatedTarget) document.body.classList.remove('dropping');
    });
    target.addEventListener('drop', (event) => {
      if (!hasFiles(event)) return;
      event.preventDefault();
      document.body.classList.remove('dropping');
      addFiles([...event.dataTransfer.files]);
    });
  }

  source.addEventListener('paste', (event) => {
    const pasted = [...event.clipboardData.files];
    // Office programs add a picture of the text they copy: prefer the text.
    if (pasted.length === 0 || event.clipboardData.types.includes('text/plain')) return;
    event.preventDefault();
    // Screenshots are all called image.png: don't replace the previous one.
    addFiles(pasted.map((file) => {
      const [, stem, extension] = /^(.*?)(\.[^.]*)?$/.exec(file.name);
      let name = file.name;
      for (let i = 2; files.files.has(name); ++i) name = `${stem}-${i}${extension ?? ''}`;
      return new File([file], name, { type: file.type });
    }));
  });

  buttons.add.addEventListener('click', () => picker.click());
  picker.addEventListener('change', async () => {
    await addFiles([...picker.files]);
    picker.value = ''; // so the same file can be picked again
  });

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

  buttons.reset.addEventListener('click', async () => {
    if (!confirm('Discard your changes and added files, and go back to the original deck?')) return;
    for (const name of [...files.files.keys()]) await files.remove(name);
    updateFiles();
    setSource(original);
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

  updateFiles();
  setSource(draft.load() ?? original);
  source.disabled = false;
  buttons.add.disabled = false;
  buttons.download.disabled = false;
  buttons.present.disabled = false;
  buttons.present.hidden = !document.fullscreenEnabled; // e.g. Safari on iPhone
}

main().catch((error) => {
  status.textContent = error.message ?? String(error);
  status.classList.add('failed');
  console.error(error);
});
