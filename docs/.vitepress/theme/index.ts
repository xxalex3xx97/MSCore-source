import DefaultTheme from 'vitepress/theme'
import './custom.css'

export default {
  extends: DefaultTheme,
  enhanceApp() {
    if (typeof window === 'undefined') return
    // scroll reveal: tiny, transform/opacity only (CSS does the motion, .rv-in is added once in view)
    const reduce = matchMedia('(prefers-reduced-motion: reduce)').matches
    if (reduce || !('IntersectionObserver' in window)) return
    const io = new IntersectionObserver((es) => es.forEach((e) => {
      if (e.isIntersecting || e.boundingClientRect.top < 0) { e.target.classList.add('rv-in'); io.unobserve(e.target) }
    }), { rootMargin: '0px 0px -8% 0px' })
    const scan = () => document.querySelectorAll('.vp-doc h2, .vp-doc h3, .vp-doc table, .vp-doc div[class*="language-"], .vp-doc .custom-block').forEach((el) => {
      if (el.classList.contains('rv')) return
      el.classList.add('rv'); io.observe(el)
    })
    window.addEventListener('load', () => { scan(); document.documentElement.classList.add('rv-on') })
    new MutationObserver(() => requestAnimationFrame(scan)).observe(document.body, { childList: true, subtree: true })
  },
}
