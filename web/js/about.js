// Opens gallery photos in place. Without it the links still open the photo.
const viewer = document.getElementById('viewer');
const links = [...document.querySelectorAll('.gallery a')];
let index = 0;

function show(next) {
  index = (next + links.length) % links.length;
  const image = viewer.querySelector('img');
  image.src = links[index].href;
  image.alt = links[index].querySelector('img').alt;
  viewer.querySelector('p').textContent = links[index].dataset.caption;
}

links.forEach((link, i) => link.addEventListener('click', (event) => {
  if (event.ctrlKey || event.metaKey || event.shiftKey) return;
  event.preventDefault();
  show(i);
  viewer.showModal();
}));
viewer.addEventListener('click', (event) => {
  const { step, close } = event.target.dataset;
  if (step) show(index + Number(step));
  else if (close !== undefined || event.target === viewer) viewer.close();
});
viewer.addEventListener('keydown', (event) => {
  if (event.key === 'ArrowLeft') show(index - 1);
  if (event.key === 'ArrowRight') show(index + 1);
});
