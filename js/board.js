// The photo of the box, and what lies on it: the buttons, the papers with their titles, the screen.
import { prettyName } from './time-panel.js?v=8301ecf3';

function place(node, { x, y }, width) {
  node.style.left = `${x}%`;
  node.style.top = `${y}%`;
  if (width) node.style.width = `${width}%`;
}

function createHotspot(position, diameter, label, extraClass = '') {
  const node = document.createElement('button');
  node.type = 'button';
  node.className = `hotspot ${extraClass}`;
  node.setAttribute('aria-label', label);
  node.disabled = true;
  place(node, position, diameter);
  return node;
}

function createPaper(position) {
  const paper = document.createElement('div');
  paper.className = 'title';
  paper.hidden = true;
  paper.append(document.createElement('span'));
  place(paper, position, position.width);
  paper.style.height = `${position.height}%`;
  return paper;
}

// spots: hotspots.json
export function createBoard({ board, oled, spots }) {
  const buttons = spots.buttons.map((spot, index) => createHotspot(spot, spots.diameter, `Button ${index + 1}`));
  const papers = spots.buttons.map(({ title }) => createPaper(title));
  const secret = createHotspot(spots.secret, spots.secret.diameter, 'Secret button', 'secret');
  board.append(...buttons, ...papers, secret);
  place(oled, spots.display, spots.display.width);
  oled.style.height = `${spots.display.height}%`;

  return {
    buttons,
    secret,
    // A new paper over the one in the photo while a button plays something else.
    // replaced: button -> title. folders: what each button plays, for its name to a screen reader
    showTitles(replaced, folders) {
      papers.forEach((paper, index) => {
        const title = replaced.get(index) ?? '';
        paper.hidden = !title;
        if (paper.firstChild.textContent !== title) paper.firstChild.textContent = title;
        const label = folders[index] && `Button ${index + 1}: ${title || prettyName(folders[index])}`;
        if (label && buttons[index].getAttribute('aria-label') !== label) buttons[index].setAttribute('aria-label', label);
      });
    },
  };
}

// Dragging with the mouse moves the photo, like a finger does natively
export function dragToScroll(stage) {
  stage.addEventListener('pointerdown', (event) => {
    if (event.pointerType !== 'mouse' || event.button !== 0 || event.target.closest('button')) return;
    let { clientX: x, clientY: y } = event;
    const dragging = new AbortController();
    const { signal } = dragging;
    addEventListener('pointermove', (next) => {
      stage.scrollBy(x - next.clientX, y - next.clientY);
      ({ clientX: x, clientY: y } = next);
    }, { signal });
    for (const type of ['pointerup', 'pointercancel', 'blur']) addEventListener(type, () => dragging.abort(), { signal });
  });
}
