export type User = { id: string; name: string; email: string };
export type Device = {
  id: string; name: string; desiredEnabled: boolean; desiredVersion: number;
  reportedEnabled: boolean | null; reportedVersion: number | null;
  lastSeenAt: string | null; pending: boolean;
};
export type StudyEvent = {
  id: string; eventId: string; time: string; userId: string; deviceId: string;
  eventType: string; payload: Record<string, unknown>;
};
export type EventPage = { events: StudyEvent[]; nextCursor: string | null };
export const API_URL = (process.env.EXPO_PUBLIC_API_URL || '').replace(/\/+$/, '');
export class ApiError extends Error {
  status: number;
  constructor(message: string, status: number) { super(message); this.status = status; }
}
export async function request<T>(path: string, token?: string, body?: unknown): Promise<T> {
  if (!/^https:\/\/[^/]+/.test(API_URL) && !(__DEV__ && /^http:\/\/[^/]+/.test(API_URL)))
    throw new Error('Configure EXPO_PUBLIC_API_URL em mobile/.env com o endereço HTTPS da API.');
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), 12000);
  try {
    const response = await fetch(`${API_URL}/api/v1${path}`, {
      method: body === undefined ? 'GET' : 'POST', signal: controller.signal,
      headers: { ...(token ? { Authorization: `Bearer ${token}` } : {}), 'Content-Type': 'application/json' },
      ...(body === undefined ? {} : { body: JSON.stringify(body) })
    });
    if (response.status === 204) return undefined as T;
    const contentType = response.headers.get('content-type') || '';
    if (!/^application\/(?:[\w.-]+\+)?json(?:\s*;|$)/i.test(contentType.trim())) {
      // Erros de proxy/tunel podem ser HTML; nao representam uma sessao expirada na API.
      if (response.status >= 500)
        throw new Error(`API indisponível (HTTP ${response.status}). Verifique se os serviços Docker e o túnel estão ativos.`);
      if (response.status === 404)
        throw new Error('Endereço da API não encontrado (HTTP 404). Confira a URL e atualize o servidor.');
      throw new Error(`A API retornou uma página em vez de JSON (HTTP ${response.status}). Confira EXPO_PUBLIC_API_URL e o túnel.`);
    }
    let data: unknown;
    try { data = await response.json(); }
    catch { throw new Error(`A API retornou JSON inválido (HTTP ${response.status}). Confira o servidor e o túnel.`); }
    if (!response.ok) {
      const error = data && typeof data === 'object' && 'error' in data ? data.error : undefined;
      throw new ApiError(typeof error === 'string' && error ? error : 'Falha na comunicação.', response.status);
    }
    return data as T;
  } finally { clearTimeout(timer); }
}
export const streamUrl = () => `${API_URL.replace(/^http/, 'ws')}/api/v1/stream`;
