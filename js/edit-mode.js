// ?edit=1: drag the hotspots onto a new photo and copy the JSON into hotspots.json.
export function startEditMode({ board, spots, hotspots, output }) {
  const print = () => { output.value = JSON.stringify(spots, null, 2); };
  output.hidden = false;
  output.addEventListener('focus', () => output.select());
  for (const { node, position } of hotspots) {
    node.disabled = false;
    node.addEventListener('pointerdown', (event) => {
      event.preventDefault();
      node.setPointerCapture(event.pointerId);
    });
    node.addEventListener('pointermove', (event) => {
      if (!node.hasPointerCapture(event.pointerId)) return;
      const rect = board.getBoundingClientRect();
      position.x = Math.round(((event.clientX - rect.left) / rect.width) * 10000) / 100;
      position.y = Math.round(((event.clientY - rect.top) / rect.height) * 10000) / 100;
      node.style.left = `${position.x}%`;
      node.style.top = `${position.y}%`;
      print();
    });
  }
  print();
}
