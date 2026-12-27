// Images and point clouds added to the editor from the user's computer. They are
// never uploaded: the browser keeps a copy in this site's IndexedDB storage, so
// they are still there after a reload. A deck refers to them by file name.
const STORE = 'files';

const promisify = (request) =>
  new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });

function openDatabase() {
  const request = indexedDB.open('slides-md', 1);
  request.onupgradeneeded = () => request.result.createObjectStore(STORE);
  return promisify(request);
}

export class LocalFiles {
  // Files are stored per deck, under [deck, name].
  constructor(deck) {
    this.deck = deck;
    this.database = null; // stays null if the browser offers no storage
    this.files = new Map(); // name -> { blob, url }
  }

  async load() {
    try {
      this.database = await openDatabase();
      const store = this.database.transaction(STORE).objectStore(STORE);
      const range = IDBKeyRange.bound([this.deck], [this.deck, []]);
      const [keys, blobs] = await Promise.all([
        promisify(store.getAllKeys(range)), promisify(store.getAll(range))]);
      keys.forEach(([, name], i) => this.#remember(name, blobs[i]));
    } catch (error) {
      console.warn('slides-md: cannot read stored files', error);
    }
  }

  // Adds or replaces a file. Returns whether it was stored; if not (storage
  // full or disabled), it can be used until the page is closed.
  async add(name, blob) {
    this.#remember(name, blob);
    return this.#write((store) => store.put(blob, [this.deck, name]));
  }

  async remove(name) {
    URL.revokeObjectURL(this.files.get(name)?.url);
    this.files.delete(name);
    return this.#write((store) => store.delete([this.deck, name]));
  }

  // name -> blob: URL, which the page can load like any other URL.
  urls() {
    return new Map([...this.files].map(([name, file]) => [name, file.url]));
  }

  #remember(name, blob) {
    URL.revokeObjectURL(this.files.get(name)?.url);
    this.files.set(name, { blob, url: URL.createObjectURL(blob) });
  }

  async #write(change) {
    if (!this.database) return false;
    try {
      const transaction = this.database.transaction(STORE, 'readwrite');
      change(transaction.objectStore(STORE));
      await new Promise((resolve, reject) => {
        transaction.oncomplete = resolve;
        transaction.onabort = () => reject(transaction.error);
      });
      return true;
    } catch (error) {
      console.warn('slides-md: cannot store files', error);
      return false;
    }
  }
}
