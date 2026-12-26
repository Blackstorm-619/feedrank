// Typed client for the FeedRank REST API. Every call goes through request(),
// which turns any failure into an ApiError with a status and a code.
import type {
  ApiErrorCode,
  CreatedComment,
  DeleteResult,
  FeedPost,
  Health,
  LikeResult,
  Post,
  PostDetail,
  SeedSummary,
  User,
} from './types';

/** Base path for API calls. Proxied to the backend by Vite (dev) or nginx (Docker). */
export const API_BASE: string = import.meta.env.VITE_API_BASE ?? '/api';

export class ApiError extends Error {
  readonly status: number;
  readonly code: ApiErrorCode;

  constructor(status: number, code: ApiErrorCode, message: string) {
    super(message);
    this.name = 'ApiError';
    this.status = status;
    this.code = code;
  }
}

type Method = 'GET' | 'POST' | 'DELETE';

interface RequestOptions {
  method?: Method;
  body?: unknown;
  query?: Record<string, string | number | undefined>;
  signal?: AbortSignal;
}

function buildUrl(path: string, query?: RequestOptions['query']): string {
  const params = new URLSearchParams();
  for (const [key, value] of Object.entries(query ?? {})) {
    if (value !== undefined) params.set(key, String(value));
  }
  const qs = params.toString();
  return `${API_BASE}${path}${qs ? `?${qs}` : ''}`;
}

function isErrorBody(value: unknown): value is { error: { code: ApiErrorCode; message: string } } {
  if (typeof value !== 'object' || value === null || !('error' in value)) return false;
  const err = (value as { error: unknown }).error;
  return typeof err === 'object' && err !== null && 'code' in err && 'message' in err;
}

export async function request<T>(path: string, options: RequestOptions = {}): Promise<T> {
  const { method = 'GET', body, query, signal } = options;

  let response: Response;
  try {
    response = await fetch(buildUrl(path, query), {
      method,
      signal,
      headers: body === undefined ? undefined : { 'Content-Type': 'application/json' },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
  } catch (err) {
    if (err instanceof DOMException && err.name === 'AbortError') throw err;
    throw new ApiError(0, 'network', 'Cannot reach the FeedRank API');
  }

  const text = await response.text();
  let data: unknown = undefined;
  if (text) {
    try {
      data = JSON.parse(text);
    } catch {
      data = undefined;
    }
  }

  if (!response.ok) {
    if (isErrorBody(data)) throw new ApiError(response.status, data.error.code, data.error.message);
    throw new ApiError(response.status, 'http_error', `HTTP ${response.status} ${response.statusText}`.trim());
  }
  if (data === undefined) {
    throw new ApiError(response.status, 'http_error', 'Expected a JSON response');
  }
  return data as T;
}

// ---- Endpoints ----

export const api = {
  health: (signal?: AbortSignal) => request<Health>('/health', { signal }),

  listUsers: (signal?: AbortSignal) => request<User[]>('/users', { signal }),

  createUser: (username: string) => request<User>('/users', { method: 'POST', body: { username } }),

  userPosts: (userId: number, viewerId?: number, signal?: AbortSignal) =>
    request<Post[]>(`/users/${userId}/posts`, { query: { viewer_id: viewerId }, signal }),

  feed: (opts: { limit?: number; viewerId?: number; signal?: AbortSignal } = {}) =>
    request<FeedPost[]>('/feed', {
      query: { limit: opts.limit, viewer_id: opts.viewerId },
      signal: opts.signal,
    }),

  createPost: (userId: number, content: string) =>
    request<Post>('/posts', { method: 'POST', body: { user_id: userId, content } }),

  getPost: (postId: number, viewerId?: number, signal?: AbortSignal) =>
    request<PostDetail>(`/posts/${postId}`, { query: { viewer_id: viewerId }, signal }),

  deletePost: (postId: number, userId: number) =>
    request<DeleteResult>(`/posts/${postId}`, { method: 'DELETE', body: { user_id: userId } }),

  like: (postId: number, userId: number) =>
    request<LikeResult>(`/posts/${postId}/like`, { method: 'POST', body: { user_id: userId } }),

  unlike: (postId: number, userId: number) =>
    request<LikeResult>(`/posts/${postId}/unlike`, { method: 'POST', body: { user_id: userId } }),

  addComment: (postId: number, userId: number, text: string) =>
    request<CreatedComment>(`/posts/${postId}/comments`, {
      method: 'POST',
      body: { user_id: userId, text },
    }),

  /** Dev only (FEEDRANK_DEV=1): wipes the database and loads demo data. */
  seed: () => request<SeedSummary>('/dev/seed', { method: 'POST' }),
};
