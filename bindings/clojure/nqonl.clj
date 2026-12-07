(require '[clojure.string :as str])
(assert (every? #(str/includes? % "=") (str/split "name=demo version=1.0 private=true" #" ")))
(println "CLOJURE_NQONL_OK")
