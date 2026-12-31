'use strict';

const sanitizeHtml = require('sanitize-html');

function stripHtml(input) {
  return sanitizeHtml(input || '', { allowedTags: [], allowedAttributes: {} });
}

function mergeClasses(attribs, extra) {
  if (!extra.length) return attribs;
  const classes = new Set(String(attribs.class || '').split(/\s+/).filter(Boolean));
  for (const name of extra) classes.add(name);
  return { ...attribs, class: Array.from(classes).join(' ') };
}

// Convierte los estilos que antes se permitían en las noticias a clases del
// portal (public/assets/css/custom.css), para que el HTML guardado no necesite
// atributos style inline bajo la CSP del panel.
function transformParagraph(tagName, attribs) {
  const { style, ...rest } = attribs;
  const match = String(style || '').match(/(?:^|;)\s*text-align\s*:\s*(left|right|center|justify)\b/i);
  if (!match) return { tagName, attribs: rest };
  const value = match[1].toLowerCase();
  return { tagName, attribs: mergeClasses(rest, [value === 'center' ? 'center' : `align-${value}`]) };
}

function transformImage(tagName, attribs) {
  const { style, ...rest } = attribs;
  const css = String(style || '');
  const classes = [];
  if (/(?:^|;)\s*margin\s*:\s*[^;]*\bauto\b/i.test(css)) classes.push('img-center');
  if (/(?:^|;)\s*display\s*:\s*inline-block\b/i.test(css)) classes.push('img-inline');
  const width = css.match(/(?:^|;)\s*width\s*:\s*(\d+)px\b/i);
  const height = css.match(/(?:^|;)\s*height\s*:\s*(\d+)px\b/i);
  if (width && !rest.width) rest.width = width[1];
  if (height && !rest.height) rest.height = height[1];
  return { tagName, attribs: mergeClasses(rest, classes) };
}

function sanitizeNewsBody(body, allowHtml) {
  const raw = (body || '').trim();
  if (!allowHtml) {
    const escaped = sanitizeHtml(raw, { allowedTags: [], allowedAttributes: {} });
    return escaped.replace(/\r?\n/g, '<br>');
  }

  return sanitizeHtml(raw, {
    allowedTags: [
      'p', 'br', 'strong', 'em', 'u', 's',
      'ul', 'ol', 'li', 'blockquote', 'hr',
      'a', 'img',
      'h1', 'h2', 'h3', 'h4', 'h5', 'h6',
      'iframe'
    ],
    allowedAttributes: {
      a: ['href', 'title', 'target', 'rel', 'class'],
      p: ['class'],
      div: ['class'],
      img: ['src', 'alt', 'title', 'width', 'height', 'loading', 'class'],
      iframe: ['src', 'width', 'height', 'frameborder', 'allow', 'allowfullscreen', 'class']
    },
    allowedSchemes: ['http', 'https', 'mailto'],
    allowedSchemesByTag: {
      img: ['http', 'https'],
      iframe: ['http', 'https']
    },
    allowedIframeHostnames: ['www.youtube.com', 'youtube.com', 'youtu.be', 'player.vimeo.com'],
    transformTags: {
      a: (tagName, attribs) => ({
        tagName: 'a',
        attribs: {
          ...attribs,
          rel: 'noopener noreferrer',
          target: '_blank'
        }
      }),
      p: transformParagraph,
      img: transformImage
    }
  });
}

// Defensa en profundidad al mostrar una noticia: las filas viejas o cargadas
// fuera del panel pueden no haber pasado por sanitizeNewsBody.
function newsBodyForDisplay(row) {
  const body = String(row && row.body ? row.body : '');
  if (row && Number(row.body_is_html) === 1) return sanitizeNewsBody(body, true);
  return sanitizeHtml(body, { allowedTags: ['br'], allowedAttributes: {} });
}

module.exports = { stripHtml, sanitizeNewsBody, newsBodyForDisplay };
