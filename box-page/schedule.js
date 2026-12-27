// config.json of a timed folder, as the form shows it. The rules are the ones of ModeConfigParser
// and ConfigLoaderImpl. All times are the wall time of the box and never pass through a time zone.
export const DAYS = ['monday', 'tuesday', 'wednesday', 'thursday', 'friday', 'saturday', 'sunday'];

// Box time: seconds that read as local time when shown as UTC, like /clock
export function dateText(epoch) {
  return new Date(epoch * 1000).toISOString().slice(0, 10);
}

export function readSchedule(config) {
  const own = Array.isArray(config.timeWindows) ? config.timeWindows : config.startTime && config.endTime ? [config] : [];
  return {
    play: config.append ? 'after' : config.prepend ? 'before' : 'instead',
    priority: config.priority ?? 0,
    windows: own.map((source) => {
      const own = source === config ? {} : source;
      if (source.startDateTime && source.endDateTime) {
        return { kind: 'dates', start: source.startDateTime.slice(0, 16), end: source.endDateTime.slice(0, 16), source: own };
      }
      const times = { start: source.startTime ?? '00:00', end: source.endTime ?? '00:00', source: own };
      return source.days ? { kind: 'days', days: source.days.map((day) => day.toLowerCase()), ...times } : { kind: 'daily', ...times };
    }),
  };
}

// before: the file as it was, so keys this page does not know stay
export function writeSchedule(schedule, before = {}) {
  const { startTime, endTime, prepend, append, timeWindows, ...rest } = before;
  const config = { ...rest };
  if (schedule.play === 'before') config.prepend = true;
  if (schedule.play === 'after') config.append = true;
  config.priority = schedule.priority;
  const samePriority = schedule.priority === (before.priority ?? 0);
  config.timeWindows = schedule.windows.flatMap((window) => {
    const { days, startTime, endTime, startDateTime, endDateTime, priority, ...other } = window.source ?? {};
    if (samePriority && priority !== undefined) other.priority = priority;
    if (window.kind === 'dates') {
      // The end minute counts, as it does for the other kinds
      const seconds = endDateTime?.slice(0, 16) === window.end ? endDateTime.slice(16) : ':59Z';
      return [{ ...other, startDateTime: `${window.start}:00Z`, endDateTime: window.end + seconds }];
    }
    if (window.kind === 'daily') return [{ ...other, startTime: window.start, endTime: window.end }];
    const isTest = window.days.some((day) => day.startsWith('test'));
    if (window.end > window.start || isTest) return [{ ...other, days: window.days, startTime: window.start, endTime: window.end }];
    // Friday 22:00 to 06:00 in one window would be Friday morning and Friday evening
    const nextDays = window.days.map((day) => DAYS[(DAYS.indexOf(day) + 1) % 7]);
    const evening = { ...other, days: window.days, startTime: window.start, endTime: '23:59' };
    return window.end === '00:00' ? [evening] : [evening, { ...other, days: nextDays, startTime: '00:00', endTime: window.end }];
  });
  return config;
}

// What would keep the folder closed for ever without a word from the box
export function scheduleProblem(schedule) {
  if (!Number.isInteger(schedule.priority) || schedule.priority < 0) return 'Priority must be 0 or more.';
  if (schedule.windows.length === 0) return 'Add at least one time.';
  for (const window of schedule.windows) {
    const pattern = window.kind === 'dates' ? /^\d{4}-\d\d-\d\dT\d\d:\d\d$/ : /^\d\d:\d\d$/;
    if (!pattern.test(window.start) || !pattern.test(window.end)) return 'Fill in every start and end.';
    if (window.kind === 'dates' && window.end <= window.start) return 'The end must be after the start.';
    if (window.kind !== 'dates' && window.end === window.start) return 'Start and end are the same. For a whole day use 00:00 to 23:59.';
    if (window.kind === 'days' && window.days.length === 0) return 'Choose at least one day.';
  }
  return '';
}

export function isOpenAt(schedule, epoch) {
  const now = new Date(epoch * 1000).toISOString();
  const time = now.slice(11, 16);
  const day = DAYS[(new Date(epoch * 1000).getUTCDay() + 6) % 7];
  const inHours = ({ start, end }) => (start < end ? time >= start && time <= end : start > end && (time >= start || time <= end));
  return schedule.windows.some((window) => {
    if (window.kind === 'dates') return now.slice(0, 16) >= window.start && now.slice(0, 16) <= window.end;
    if (window.kind === 'daily') return inHours(window);
    const isTest = window.days.some((name) => name.startsWith('test'));
    return (isTest ? Number(time.slice(3)) % 2 === 1 : window.days.includes(day)) && inHours(window);
  });
}

export function describeWindow(window) {
  const hours = window.start === '00:00' && window.end === '23:59' ? 'all day' : `${window.start} to ${window.end}`;
  if (window.kind === 'dates') return `${window.start.replace('T', ' ')} to ${window.end.replace('T', ' ')}`;
  if (window.kind === 'daily') return `Every day, ${hours}`;
  if (window.days.some((day) => day.startsWith('test'))) return 'Test: every odd minute';
  return `${window.days.map((day) => day[0].toUpperCase() + day.slice(1, 3)).join(', ')}, ${hours}`;
}

export const PRESETS = [
  { id: 'night', label: 'Every night', folder: 'evening' },
  { id: 'days', label: 'Certain weekdays', folder: 'weekdays' },
  { id: 'weekend', label: 'Weekend', folder: 'weekend' },
  { id: 'event', label: 'One event', folder: 'event' },
  { id: 'eve', label: "New Year's Eve", folder: 'new-years-eve' },
  { id: 'new-year', label: 'New Year, 1 to 3 January', folder: 'new-year' },
  { id: 'test', label: 'Test, every odd minute', folder: 'test' },
];

// epoch: the clock of the box
export function presetSchedule(id, epoch) {
  const today = dateText(epoch);
  // During the first days of January the turn of the year is the one that just was
  const newYear = Number(today.slice(0, 4)) + (today.slice(5) <= '01-03' ? 0 : 1);
  const dates = (start, end) => [{ kind: 'dates', start, end }];
  const make = (play, priority, windows) => ({ play, priority, windows });
  switch (id) {
    case 'night': return make('before', 1, [{ kind: 'daily', start: '23:00', end: '05:59' }]);
    case 'days': return make('instead', 1, [{ kind: 'days', days: ['friday'], start: '00:00', end: '23:59' }]);
    case 'weekend': return make('instead', 1, [
      { kind: 'days', days: ['friday'], start: '18:00', end: '23:59' },
      { kind: 'days', days: ['saturday', 'sunday'], start: '00:00', end: '23:59' }]);
    case 'event': return make('instead', 10, dates(`${today}T12:00`, `${dateText(epoch + 2 * 86400)}T18:00`));
    case 'eve': return make('before', 5, dates(`${newYear - 1}-12-31T00:00`, `${newYear - 1}-12-31T23:59`));
    case 'new-year': return make('before', 5, dates(`${newYear}-01-01T00:00`, `${newYear}-01-03T23:59`));
    default: return make('instead', 999, [{ kind: 'days', days: ['test'], start: '00:00', end: '23:59' }]);
  }
}
