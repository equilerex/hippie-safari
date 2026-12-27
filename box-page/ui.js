// What every view of the page is made of: elements, messages, questions, and one job at a time.
import { nameProblem } from './card.js';

export const $ = (id) => document.getElementById(id);

// Shared by the views. open(view) goes to another one, app.js sets it
export const page = { folder: '/audio', busy: false, unsaved: false, open: () => {} };

// Text always goes in as text: names and logs come from files
export function el(tag, attributes = {}, ...children) {
  const element = document.createElement(tag);
  for (const [name, value] of Object.entries(attributes)) {
    if (name in element && name !== 'list') element[name] = value;
    else element.setAttribute(name, value);
  }
  element.append(...children.filter((child) => child !== '' && child !== null && child !== undefined));
  return element;
}
export const button = (label, onclick, className = '') => el('button', { type: 'button', onclick, className }, label);

let messageTimer = 0;
export function say(text, isBad = false) {
  clearTimeout(messageTimer);
  $('message').textContent = text;
  $('message').className = isBad ? 'bad' : '';
  $('message').hidden = false;
  messageTimer = setTimeout(() => { $('message').hidden = true; }, isBad ? 12000 : 4000);
}

export function progressText(text) { $('progress').firstElementChild.textContent = text; }
export function progress(share) { $('progress').lastElementChild.value = share; }

// One job at a time, the box has one connection. Shows what goes wrong.
export async function work(text, job) {
  if (page.busy) return say('Wait until the box is done.', true);
  page.busy = true;
  progressText(text);
  $('progress').lastElementChild.removeAttribute('value');
  $('progress').hidden = false;
  try {
    return await job();
  } catch (error) {
    if (error.status === 401) showLogin();
    say(error.message, true);
    if (!('status' in error)) console.error(error);
  } finally {
    page.busy = false;
    $('progress').hidden = true;
  }
}

// Resolves with the value of the button that was pressed, null when closed
export function ask(title, body, buttons) {
  const dialog = $('dialog');
  return new Promise((resolve) => {
    const answer = (value) => {
      dialog.onclose = null;
      dialog.close();
      resolve(value);
    };
    dialog.replaceChildren(el('h2', {}, title), el('div', { className: 'body' }, ...body),
      el('div', { className: 'bar' }, ...buttons.map(([label, value, className]) =>
        button(label, () => { const result = typeof value === 'function' ? value() : value; if (result !== undefined) answer(result); }, className)),
      button('Cancel', () => answer(null))));
    dialog.onclose = () => resolve(null);
    dialog.showModal();
  });
}

export async function askName(title, value, action, extra = []) {
  const input = el('input', { value });
  const problem = el('p', { className: 'bad' });
  const take = () => {
    problem.textContent = nameProblem(input.value.trim());
    return problem.textContent ? undefined : input.value.trim();
  };
  return ask(title, [...extra, el('label', {}, 'Name', input), problem], [[action, take, 'main']]);
}

export function saveAs(blob, name) {
  const link = el('a', { href: URL.createObjectURL(blob), download: name });
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

export function showLogin() {
  $('desk').hidden = true;
  $('login').hidden = false;
  $('password').focus();
}
