import { computed } from 'vue'
import { useData, useRouter, withBase } from 'vitepress'

export function useLang() {
  const { lang } = useData()
  const router = useRouter()
  const isZh = computed(() => lang.value.startsWith('zh'))
  const t = (en: string, zh: string) => (isZh.value ? zh : en)

  const lp = (path: string) => {
    const clean = path.startsWith('/') ? path : `/${path}`
    const localized = isZh.value ? `/zh${clean === '/' ? '/' : clean}` : clean
    return withBase(localized)
  }

  const go = (path: string) => {
    router.go(lp(path))
  }

  return { isZh, t, lp, go }
}
