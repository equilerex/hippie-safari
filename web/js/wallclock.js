// The firmware reads times as local wall time written as a UTC epoch, like the
// board's RTC. These convert to and from that form.
export const wallEpoch = (date = new Date()) => Math.floor(date.getTime() / 1000) - date.getTimezoneOffset() * 60;

// "2026-12-31T00:05" from a datetime-local input, NaN if incomplete
export function epochFromInput(value) {
  const match = /^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2})/.exec(value);
  if (!match) return NaN;
  const [year, month, day, hour, minute] = match.slice(1).map(Number);
  return Date.UTC(year, month - 1, day, hour, minute) / 1000;
}

export const inputFromEpoch = (epoch) => new Date(epoch * 1000).toISOString().slice(0, 16);

export const formatEpoch = (epoch, options) =>
  new Intl.DateTimeFormat('en-GB', { timeZone: 'UTC', ...options }).format(new Date(epoch * 1000));
