# Pronunciation evaluation

## Results on 2,500 test recordings

[Per-recording results](held-out.csv) show the same test split processed with the baseline and the new age-aware reading mode. Mean absolute error (MAE) uses a 100-point scale. Pearson r measures correlation with human sentence accuracy. The first two rows use the same recordings.

| Evaluation | Graded | MAE | Pearson r |
| --- | ---: | ---: | ---: |
| Baseline | 878 | 26.83 | 0.255 |
| Revised, same 878 clips | 878 | 6.61 | 0.363 |
| Revised, all accepted | 2,101 | 8.03 | 0.559 |
| Revised, children | 1,094 of 1,280 | 7.08 | 0.321 |
| Revised, adults | 1,007 of 1,220 | 9.06 | 0.651 |

Reading coverage increased from 35.1% to 84.0%. Before applying the threshold, the baseline produced 1,850 complete numeric results and the revision produced 2,483. The revised engine abstained on 382 clips and encountered unknown words on 17. On the 2,101 accepted clips, applying the pooled calibration to the same acoustic features gave an estimated MAE of 8.50 versus 8.03 using the supplied ages.

| Human accuracy | Baseline graded | Revised graded | Revised mean | Revised MAE |
| --- | ---: | ---: | ---: | ---: |
| 1–4 | 6/161 | 64/161 | 66.90 | 31.27 |
| 5–7 | 72/602 | 404/602 | 71.78 | 8.00 |
| 8–10 | 800/1,737 | 1,633/1,737 | 79.05 | 7.12 |

Low-rated speech is systematically overgraded. The narrow spread of reported grades also limits fine distinctions among stronger speakers. For the 497 mismatched prompts, 10 passed, 484 were rejected and 3 contained unknown words. This is a 2.0% false acceptance rate among the 494 dictionary-covered pairs.

## Phoneme results

The model uses fractional logistic regression with a phone-specific intercept and 14 shared input values including a constant. It was fitted to 43,955 matched labels for 39 phones from the training split, using expert scores divided by two. The training harness includes complete alignments below the acceptance threshold. The deployed model needs only the coefficients in phone_model.h.

The comparison uses identical phone positions from the 2,101 accepted test readings. After stripping lexical stress digits, Python SequenceMatcher with autojunk disabled matched contiguous blocks of identical expected labels to the expert transcript. This covered 37,613 of 40,523 engine phones. All 2,500 clips retained their previous standard-mode sentence grades and acceptance decisions.

| Pearson correlation | Prior acoustic formula | Standard | Strict |
| --- | ---: | ---: | ---: |
| All phones | 0.239 | 0.353 | 0.351 |
| Children | 0.213 | 0.304 | 0.304 |
| Adults | 0.260 | 0.394 | 0.390 |

Subtracting the per-recording mean separately from expert and predicted phone scores before pooling increased correlation from 0.207 for the old formula to 0.310 for the new model. Absolute phone error fell from 25.35 to 5.92 points in standard mode. Only 813 of the 37,613 matched phones had an expert score at or below 1/2. This strong skew favors high grades.

**Error detection.** A cutoff below 50 previously flagged 392 of 813 expert errors with 4,435 false alarms. At that cutoff the new model flags just one real error and one false alarm in standard mode, or 34 real errors and 79 false alarms in strict mode. The old cutoff misses nearly all errors.

As an exploratory alternative, the median fitted grade among the 790 expert errors on accepted training readings was 88.8. Flagging standard phone grades below 88.8 (equivalently below 78.85 in strict mode with default options) found 355 of 813 errors on the test set with 2,330 false alarms. Precision was 13.2% and recall was 43.7%. These are experimental cutoffs for review. The API returns continuous grades. Individual phone diagnoses remain unreliable.

## Strict grading

Strict mode is optional. It squares the normalized sentence score and each normalized phone grade. A word averages its adjusted phones. The same 64 low-rated accepted clips were rerun with strict mode enabled. Their mean fell from 66.90 to 45.37 and mean absolute error fell from 31.27 to 12.44. The [example CSV](examples.csv) includes both modes for the original 42 recordings.

The transform also lowers grades for stronger speakers. Applied to the 1,633 accepted readings rated 8–10, the mean falls from 79.05 to 62.68. Across all 2,101 accepted clips it raises mean absolute error from 8.03 to 20.81. Standard mode remains the default for comparisons with human grades.

## Reproduce the reading benchmark

Use a local checkout of [SpeechOcean762](https://github.com/jimbozhang/speechocean762) with WAVE, resource/scores.json, train and test. The developer tools use Python 3.10 or later and the standard library. The deployed speech engine uses neither Python nor the evaluation data. Run from the project root on Linux.

```sh
cmake -S . -B bench -DGOP_SHARED=ON -DGOP_EVALUATION=ON -DCMAKE_BUILD_TYPE=Release
cmake --build bench --parallel
python3 evaluation/corpus.py bench/libgop.so /path/to/speechocean762 train bench/train.csv
python3 evaluation/fit.py bench/train.csv bench/calibration.h
diff calibration.h bench/calibration.h
python3 evaluation/fit_phones.py bench/train.csv /path/to/speechocean762/resource/scores.json bench/phone_model.h
diff phone_model.h bench/phone_model.h
python3 evaluation/corpus.py bench/libgop.so /path/to/speechocean762 test bench/test.csv
python3 evaluation/phone_metrics.py bench/test.csv /path/to/speechocean762/resource/scores.json
```

The optional evaluation build exposes the pre-calibration quality through gop_quality and the aligned feature vectors through gop_phone_features. The CSV includes 14 features per expected phone in the order defined by phone_features in gop.cpp. Use the training CSV only for fitting. The checked-in headers contain the fitted values. The test command evaluates those values. To use updated mappings, copy the new headers into the source root and rebuild before testing.

The harness retains diagnostic scores below the acceptance threshold. For deployment metrics, count only rows with status 0 as graded. Status 5 is a word missing from the dictionary and 6 is insufficient evidence. The report uses the corpus sentence accuracy multiplied by 10 as the target. An empty grade represents abstention.

## Method

The official training and test sets each contain 2,500 clips by 125 distinct speakers with no overlap in speaker IDs. All speakers have Mandarin as their first language. The original 36 learner examples were drawn from the test split and were inspected during development. Treat this as a development benchmark. The calibration fit uses only training labels. Of those, 2,478 produced a numeric training feature and 22 had unknown words.

The raw quality uses mean context-dependent acoustic fit, relative phone margin, independent phone agreement, a duration term peaking at 100 ms, and temporal coverage. Training bins quality in tenths and estimates mean human accuracy. The pooled curve includes five linear prior observations per interior bin. Age-specific bins include 50 pooled prior observations. Values increase monotonically, with fixed endpoints of 0 and 100. At runtime the interpolated result contributes 80% of the grade and raw quality contributes 20%. Weak acoustic evidence limits the maximum grade. The API defaults to pooled grading. For the corpus runs we set each speaker's recorded age.

The baseline was the original Linux engine from commit 9f2e7cc with its default 0.50 match threshold. For the unrelated-prompt check, sort all IDs by (numeric ID × 16807) modulo 2147483647, take every fifth entry starting at the first and replace each prompt with the preceding entry's prompt in that subset, wrapping at the beginning. Evaluate only test audio. The false-acceptance estimate applies to these mismatched prompts.

The additional native reference is the first take of each of six [Kathleen](https://github.com/rhasspy/dataset-voice-kathleen) prompts a0001 through a0006, downmixed and low-pass filtered before 3:1 decimation. These have one speaker and no expert labels. The [Free Spoken Digit Dataset](https://github.com/Jakobovski/free-spoken-digit-dataset/blob/master/metadata.py) check uses all ten digits by six speakers. Take 0 was used for development and take 1 for comparison. Each 8 kHz recording was linearly upsampled to 16 kHz and padded by 150 ms on each side. The valid list contains the preceding, spoken and following digit modulo 10. The negative list contains offsets +2, +3 and +4. The three accents outside the US group are represented by only one or two speakers each.

## Original examples

[Individual results and audio sources](examples.csv) include all 42 recordings. Learners used their reported ages and the native reference used the pooled profile. Means include only accepted results. A rejected clip has no numeric grade.

| Group | Baseline graded | Revised graded | Revised mean / 100 |
| --- | ---: | ---: | ---: |
| Accuracy 1–4 | 0/12 | 3/12 | 69.5 |
| Accuracy 6–7 | 2/12 | 10/12 | 74.0 |
| Accuracy 9–10 | 7/12 | 12/12 | 79.7 |
| Native US reference | 5/6 | 6/6 | 84.9 |

The three accepted low-rated examples were substantially overgraded. On “Relies come do” the expert accuracy was 4/10 and the engine gave 76.39/100. The group mean hides the nine abstentions. Native-speaker status supplies no numeric grading target.

## Additional speakers

[Digit results](digits.csv) use a dash for rejected choices. Each clip was evaluated once as a reading, once with a valid choice list and once with the spoken digit excluded.

| Accent label | Clips | Revised reading graded | Correct choice before → after | Wrong-list acceptances before → after |
| --- | ---: | ---: | ---: | ---: |
| US | 20 | 13 | 9 → 12 | 0 → 1 |
| Belgian French | 10 | 6 | 2 → 3 | 1 → 1 |
| German | 20 | 13 | 9 → 13 | 1 → 2 |
| Greek | 10 | 7 | 3 → 6 | 1 → 0 |
| Total | 60 | 39 | 23 → 34 | 3 → 4 |

The revised matcher rejected 26 valid attempts and made zero incorrect selections with a valid list. The out-of-list false acceptance rate went from 5.0% to 6.7%. The data has no expert pronunciation grades. The recording bandwidth and small speaker count limit generalization.
