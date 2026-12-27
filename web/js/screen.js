// Paints the picture the firmware draws for the display of the box: 8 rows of 128 bytes, the lowest
// bit of a byte is the top one of 8 pixels.
const ON = [95, 212, 255], OFF = [16, 20, 24];
const WIDTH = 128, HEIGHT = 64;

export function showScreen(canvas, firmware) {
  const context = canvas.getContext('2d');
  const image = context.createImageData(WIDTH, HEIGHT);
  const next = () => {
    const picture = firmware.screen();
    if (picture) {
      for (let y = 0; y < HEIGHT; y++) {
        for (let x = 0; x < WIDTH; x++) {
          const on = picture[(y >> 3) * WIDTH + x] >> (y & 7) & 1;
          image.data.set(on ? ON : OFF, (y * WIDTH + x) * 4);
          image.data[(y * WIDTH + x) * 4 + 3] = 255;
        }
      }
      context.putImageData(image, 0, 0);
    }
    requestAnimationFrame(next);
  };
  next();
}
