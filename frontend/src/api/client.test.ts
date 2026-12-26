import { afterEach, describe, expect, it, vi } from 'vitest';

import { ApiError, api, request } from './client';

function mockFetch(status: number, body: string, statusText = '') {
  const fn = vi.fn(async () => new Response(body, { status, statusText }));
  vi.stubGlobal('fetch', fn);
  return fn;
}

afterEach(() => {
  vi.unstubAllGlobals();
});

describe('request', () => {
  it('returns parsed JSON on success', async () => {
    mockFetch(200, '{"status":"ok","db":"ok"}');
    await expect(api.health()).resolves.toEqual({ status: 'ok', db: 'ok' });
  });

  it('maps the backend error shape to ApiError', async () => {
    mockFetch(409, '{"error":{"code":"conflict","message":"username already taken"}}');
    const err = await api.createUser('maya').catch((e: unknown) => e);
    expect(err).toBeInstanceOf(ApiError);
    expect(err).toMatchObject({ status: 409, code: 'conflict', message: 'username already taken' });
  });

  it('handles non-JSON error responses (e.g. proxy 502)', async () => {
    mockFetch(502, '<html>Bad Gateway</html>', 'Bad Gateway');
    await expect(request('/feed')).rejects.toMatchObject({ status: 502, code: 'http_error' });
  });

  it('turns network failures into a network ApiError', async () => {
    vi.stubGlobal('fetch', vi.fn(async () => Promise.reject(new TypeError('fetch failed'))));
    await expect(api.listUsers()).rejects.toMatchObject({ status: 0, code: 'network' });
  });

  it('rethrows aborts unchanged so callers can ignore them', async () => {
    vi.stubGlobal('fetch', vi.fn(async () => Promise.reject(new DOMException('aborted', 'AbortError'))));
    await expect(api.listUsers()).rejects.toMatchObject({ name: 'AbortError' });
  });
});

describe('endpoints', () => {
  it('builds feed query params and skips undefined ones', async () => {
    const fetchMock = mockFetch(200, '[]');
    await api.feed({ limit: 20, viewerId: 3 });
    await api.feed();
    expect(fetchMock.mock.calls.map((c) => (c as unknown[])[0])).toEqual(['/api/feed?limit=20&viewer_id=3', '/api/feed']);
  });

  it('sends JSON bodies with the right method and path', async () => {
    const fetchMock = mockFetch(200, '{"post_id":5,"liked":true,"likes_count":4}');
    await api.like(5, 2);
    const [url, init] = fetchMock.mock.calls[0] as unknown as [string, RequestInit];
    expect(url).toBe('/api/posts/5/like');
    expect(init.method).toBe('POST');
    expect(init.headers).toEqual({ 'Content-Type': 'application/json' });
    expect(JSON.parse(init.body as string)).toEqual({ user_id: 2 });
  });

  it('userPosts hits the per-user endpoint with the viewer', async () => {
    const fetchMock = mockFetch(200, '[]');
    await api.userPosts(4, 2);
    expect((fetchMock.mock.calls[0] as unknown[])[0]).toBe('/api/users/4/posts?viewer_id=2');
  });

  it('DELETE carries the user id in the body', async () => {
    const fetchMock = mockFetch(200, '{"id":7,"deleted":true}');
    await api.deletePost(7, 1);
    const [url, init] = fetchMock.mock.calls[0] as unknown as [string, RequestInit];
    expect(url).toBe('/api/posts/7');
    expect(init.method).toBe('DELETE');
    expect(JSON.parse(init.body as string)).toEqual({ user_id: 1 });
  });
});
