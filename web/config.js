// Where votes and telemetry are saved. Empty hides the vote buttons and the
// telemetry page. web:publish uses config.public.js instead.
export default { api: new URL('api/', import.meta.url).href };
